//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SCMTriAssemblyMeshGenerator.h"
#include "TriSubChannelMesh.h"
#include "MooseUtils.h"
#include <cmath>
#include <memory>
#include "libmesh/edge_edge2.h"
#include "libmesh/unstructured_mesh.h"

registerMooseObject("SubChannelApp", SCMTriAssemblyMeshGenerator);
registerMooseObjectRenamed("SubChannelApp",
                           SCMTriSubChannelMeshGenerator,
                           "06/30/2027 24:00",
                           SCMTriAssemblyMeshGenerator);
registerMooseObjectRenamed("SubChannelApp",
                           TriSubChannelMeshGenerator,
                           "06/30/2027 24:00",
                           SCMTriAssemblyMeshGenerator);
registerMooseObjectRenamed("SubChannelApp",
                           SCMTriPinMeshGenerator,
                           "06/30/2027 24:00",
                           SCMTriAssemblyMeshGenerator);
registerMooseObjectRenamed("SubChannelApp",
                           TriPinMeshGenerator,
                           "06/30/2027 24:00",
                           SCMTriAssemblyMeshGenerator);

InputParameters
SCMTriAssemblyMeshGenerator::validParams()
{
  InputParameters params = MeshGenerator::validParams();
  params.addClassDescription(
      "Creates a mesh of 1D subchannels and 1D pins in a triangular lattice arrangement");
  params.addRequiredParam<unsigned int>("n_cells", "The number of cells in the axial direction");
  params.addRequiredParam<Real>("pitch", "Pitch [m]");
  params.addRequiredParam<Real>("pin_diameter", "Rod diameter [m]");
  params.addParam<Real>("unheated_length_entry", 0.0, "Unheated length at entry [m]");
  params.addRequiredParam<Real>("heated_length", "Heated length [m]");
  params.addParam<Real>("unheated_length_exit", 0.0, "Unheated length at exit [m]");
  params.addRequiredParam<unsigned int>(
      "nrings",
      "Number of fuel-pin rings per assembly, counting the center pin as the first ring [-]");
  params.addRequiredParam<Real>("flat_to_flat",
                                "Flat to flat distance for the hexagonal assembly [m]");
  params.addRequiredParam<Real>("dwire", "Wire diameter [m]");
  params.addRequiredParam<Real>("hwire", "Wire lead length [m]");
  params.addParam<std::vector<Real>>(
      "spacer_z", {}, "Axial location of spacers/vanes/mixing vanes [m]");
  params.addParam<std::vector<Real>>(
      "spacer_k", {}, "K-loss coefficient of spacers/vanes/mixing vanes [-]");
  params.addParam<Real>("Kij", 0.5, "Lateral form loss coefficient [-]");
  params.addParam<std::vector<Real>>("z_blockage",
                                     std::vector<Real>({0.0, 0.0}),
                                     "axial location of blockage (inlet, outlet) [m]");
  params.addParam<std::vector<unsigned int>>("index_blockage",
                                             std::vector<unsigned int>({0}),
                                             "index of subchannels affected by blockage");
  params.addParam<std::vector<Real>>(
      "reduction_blockage",
      std::vector<Real>({1.0}),
      "Area reduction of subchannels affected by blockage (number to muliply the area)");
  params.addParam<std::vector<Real>>("k_blockage",
                                     std::vector<Real>({0.0}),
                                     "Form loss coefficient of subchannels affected by blockage");
  params.addParam<unsigned int>("block_id", 0, "Subchannel block id");
  params.deprecateParam("block_id", "subchannel_block_id", "07/01/2027");
  params.addParam<unsigned int>("pin_block_id", 1, "Fuel Pin block id");
  return params;
}

SCMTriAssemblyMeshGenerator::SCMTriAssemblyMeshGenerator(const InputParameters & params)
  : MeshGenerator(params),
    _subchannel_block_id(getParam<unsigned int>("subchannel_block_id")),
    _pin_block_id(getParam<unsigned int>("pin_block_id")),
    _k_blockage(getParam<std::vector<Real>>("k_blockage"))
{
  _data.unheated_length_entry = getParam<Real>("unheated_length_entry");
  _data.heated_length = getParam<Real>("heated_length");
  _data.unheated_length_exit = getParam<Real>("unheated_length_exit");
  _data.spacer_z = getParam<std::vector<Real>>("spacer_z");
  _data.spacer_k = getParam<std::vector<Real>>("spacer_k");
  _data.z_blockage = getParam<std::vector<Real>>("z_blockage");
  _data.index_blockage = getParam<std::vector<unsigned int>>("index_blockage");
  _data.reduction_blockage = getParam<std::vector<Real>>("reduction_blockage");
  _data.pitch = getParam<Real>("pitch");
  _data.kij = getParam<Real>("Kij");
  _data.pin_diameter = getParam<Real>("pin_diameter");
  _data.n_cells = getParam<unsigned int>("n_cells");
  _data.n_rings = getParam<unsigned int>("nrings");
  _data.n_channels = 0;
  _data.flat_to_flat = getParam<Real>("flat_to_flat");
  _data.dwire = getParam<Real>("dwire");
  _data.hwire = getParam<Real>("hwire");
  _data.duct_to_pin_gap =
      0.5 * (_data.flat_to_flat - (_data.n_rings - 1) * _data.pitch * std::sqrt(3.0) -
             _data.pin_diameter);
  _data.npins = 0;
  _data.n_gaps = 0;

  // Read by SCMTriCoreMeshGenerator to check that assemblies placed in a core do not overlap
  declareMeshProperty<Real>("flat_to_flat", _data.flat_to_flat);

  const Real total_length =
      _data.unheated_length_entry + _data.heated_length + _data.unheated_length_exit;

  if (_data.n_rings < 2)
    paramError("nrings",
               "'nrings' must be at least 2. In this mesh generator, the center pin counts as "
               "the first ring, so a 7-pin bundle uses nrings = 2.");

  if (_data.n_cells == 0)
    paramError("n_cells", "The number of axial cells must be greater than zero");

  const Real pin_gap = _data.pitch - _data.pin_diameter;
  if (pin_gap <= 0.0)
    paramError("pitch", "The pin pitch must be greater than the pin diameter");

  if (MooseUtils::absoluteFuzzyGreaterThan(_data.dwire, pin_gap))
    paramError("dwire", "The wire diameter must not exceed the pin-to-pin gap");

  if (total_length <= 0.0)
    mooseError("Total bundle length must be greater than zero");

  if (_data.spacer_z.size() != _data.spacer_k.size())
    mooseError("Size of vector spacer_z should be equal to size of vector spacer_k");

  for (const auto spacer_z : _data.spacer_z)
    if (spacer_z < 0.0 || spacer_z > total_length)
      paramError("spacer_z", "Location of spacers should be between zero and total bundle length");

  if (_data.z_blockage.size() != 2)
    paramError("z_blockage", "Size of vector z_blockage must be 2");

  if (_data.z_blockage.front() > _data.z_blockage.back())
    paramError("z_blockage", "z_blockage inlet location must not exceed outlet location");

  if (*max_element(_data.reduction_blockage.begin(), _data.reduction_blockage.end()) > 1)
    paramError("reduction_blockage",
               "The area reduction of the blocked subchannels cannot be more than 1");

  if ((_data.index_blockage.size() != _data.reduction_blockage.size()) ||
      (_data.index_blockage.size() != _k_blockage.size()) ||
      (_data.reduction_blockage.size() != _k_blockage.size()))
    mooseError("Size of vectors: index_blockage, reduction_blockage, k_blockage, must be equal "
               "to eachother");

  SubChannelMesh::generateZGrid(_data.unheated_length_entry,
                                _data.heated_length,
                                _data.unheated_length_exit,
                                _data.n_cells,
                                _data.z_grid);

  // Defining the total length from 3 axial sections
  Real L = total_length;

  // Defining the position of the spacer grid in the numerical solution array
  std::vector<int> spacer_cell;
  for (const auto & elem : _data.spacer_z)
    spacer_cell.emplace_back(std::round(elem * _data.n_cells / L));

  // Defining the array for axial resistances
  std::vector<Real> kgrid;
  kgrid.resize(_data.n_cells + 1, 0.0);

  // Summing the spacer resistance to the grid resistance array
  for (const auto index : index_range(spacer_cell))
    kgrid[spacer_cell[index]] += _data.spacer_k[index];

  TriSubChannelMesh::buildAssembly(_data);

  if (*max_element(_data.index_blockage.begin(), _data.index_blockage.end()) >
      (_data.n_channels - 1))
    paramError("index_blockage",
               "The index of the blocked subchannel cannot be more than the max index of the "
               "subchannels");

  if ((_data.index_blockage.size() > _data.n_channels) ||
      (_data.reduction_blockage.size() > _data.n_channels) ||
      (_k_blockage.size() > _data.n_channels))
    mooseError("Size of vectors: index_blockage, reduction_blockage, k_blockage, cannot be more "
               "than the total number of subchannels");

  // Defining the 2D array for axial resistances
  _data.k_grid.resize(_data.n_channels, std::vector<Real>(_data.n_cells + 1));
  for (const auto i : make_range(_data.n_channels))
    _data.k_grid[i] = kgrid;

  // Add blockage resistance to the 2D grid resistane array
  Real dz = L / _data.n_cells;
  for (const auto i : make_range(_data.n_cells + 1))
  {
    if ((dz * i >= _data.z_blockage.front() && dz * i <= _data.z_blockage.back()))
    {
      unsigned int index(0);
      for (const auto & i_ch : _data.index_blockage)
      {
        _data.k_grid[i_ch][i] += _k_blockage[index];
        index++;
      }
    }
  }
}

void
SCMTriAssemblyMeshGenerator::buildPinMesh(MeshBase & mesh_base)
{
  if (_data.npins == 0)
    return;

  mesh_base.reserve_elem(_data.n_cells * _data.npins);
  mesh_base.reserve_nodes((_data.n_cells + 1) * _data.npins);

  _data.pin_nodes.clear();
  _data.pin_nodes.resize(_data.npins);

  // Defining the extent of the subchannel mesh to append the pin mesh to the current subchannel
  // mesh.
  const unsigned int node_sub = mesh_base.n_nodes();
  const unsigned int elem_sub = mesh_base.n_elem();

  // Add the points in the shape of a rectilinear grid. The grid is regular on the xy-plane at the
  // triangular lattice pin positions. The grid along z is also regular. Store pointers in the
  // _data.pin_nodes array so we can keep track of which points are in which pins.
  unsigned int node_id = node_sub;
  for (const auto i : make_range(_data.npins))
  {
    _data.pin_nodes[i].reserve(_data.n_cells + 1);
    for (const auto iz : make_range(_data.n_cells + 1))
      _data.pin_nodes[i].push_back(mesh_base.add_point(
          Point(_data.pin_position[i](0), _data.pin_position[i](1), _data.z_grid[iz]), node_id++));
  }

  // Add the elements which in this case are 2-node edges that link each pin's nodes vertically.
  unsigned int elem_id = elem_sub;
  for (const auto i : make_range(_data.npins))
    for (const auto iz : make_range(_data.n_cells))
    {
      Elem * elem = mesh_base.add_elem(std::make_unique<Edge2>());
      elem->subdomain_id() = _pin_block_id;
      elem->set_id(elem_id++);
      const int indx1 = (_data.n_cells + 1) * i + iz + node_sub;
      const int indx2 = (_data.n_cells + 1) * i + (iz + 1) + node_sub;
      elem->set_node(0, mesh_base.node_ptr(indx1));
      elem->set_node(1, mesh_base.node_ptr(indx2));
    }

  mesh_base.set_subdomain_name(_pin_block_id, "fuel_pins", true);
}

std::unique_ptr<MeshBase>
SCMTriAssemblyMeshGenerator::generate()
{
  auto mesh_base = buildMeshBaseObject();

  BoundaryInfo & boundary_info = mesh_base->get_boundary_info();
  mesh_base->set_spatial_dimension(3);
  mesh_base->reserve_elem(_data.n_cells * (_data.n_channels + _data.npins));
  mesh_base->reserve_nodes((_data.n_cells + 1) * (_data.n_channels + _data.npins));
  _data.nodes.resize(_data.n_channels);
  // Add the points for the give x,y subchannel positions.  The grid is hexagonal.
  //  The grid along
  // z is irregular to account for Pin spacers.  Store pointers in the _data.nodes
  // array so we can keep track of which points are in which channels.
  unsigned int node_id = 0;
  for (const auto i : make_range(_data.n_channels))
  {
    _data.nodes[i].reserve(_data.n_cells + 1);
    for (const auto iz : make_range(_data.n_cells + 1))
    {
      _data.nodes[i].push_back(mesh_base->add_point(
          Point(_data.subchannel_position[i][0], _data.subchannel_position[i][1], _data.z_grid[iz]),
          node_id++));
    }
  }

  // Add the elements which in this case are 2-node edges that link each
  // subchannel's nodes vertically.
  unsigned int elem_id = 0;
  for (const auto i : make_range(_data.n_channels))
  {
    for (const auto iz : make_range(_data.n_cells))
    {
      Elem * elem = mesh_base->add_elem(std::make_unique<Edge2>());
      elem->subdomain_id() = _subchannel_block_id;
      elem->set_id(elem_id++);
      const int indx1 = (_data.n_cells + 1) * i + iz;
      const int indx2 = (_data.n_cells + 1) * i + (iz + 1);
      elem->set_node(0, mesh_base->node_ptr(indx1));
      elem->set_node(1, mesh_base->node_ptr(indx2));

      if (iz == 0)
        boundary_info.add_side(elem, 0, 0);
      if (iz == _data.n_cells - 1)
        boundary_info.add_side(elem, 1, 1);
    }
  }
  boundary_info.sideset_name(0) = "inlet";
  boundary_info.sideset_name(1) = "outlet";
  boundary_info.nodeset_name(0) = "inlet";
  boundary_info.nodeset_name(1) = "outlet";

  // Naming the block
  mesh_base->set_subdomain_name(_subchannel_block_id, "subchannel", true);
  buildPinMesh(*mesh_base);

  mesh_base->prepare_for_use();

  // move the meta data into TriSubChannelMesh
  auto & sch_mesh = cast_ref<TriSubChannelMesh &>(*_mesh);
  sch_mesh._assemblies[0] = _data;
  sch_mesh._pin_mesh_exist = (_data.npins > 0);
  sch_mesh.computeGapCenterDistances(0);
  sch_mesh.computeAssemblyHydraulicParameters(0);

  return mesh_base;
}
