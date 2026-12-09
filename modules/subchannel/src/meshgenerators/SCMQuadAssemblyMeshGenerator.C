//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SCMQuadAssemblyMeshGenerator.h"
#include "SubChannelMesh.h"

#include "libmesh/edge_edge2.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <numeric>

registerMooseObject("SubChannelApp", SCMQuadAssemblyMeshGenerator);
registerMooseObjectRenamed("SubChannelApp",
                           SCMQuadSubChannelMeshGenerator,
                           "06/30/2027 24:00",
                           SCMQuadAssemblyMeshGenerator);
registerMooseObjectRenamed("SubChannelApp",
                           QuadSubChannelMeshGenerator,
                           "06/30/2027 24:00",
                           SCMQuadAssemblyMeshGenerator);
registerMooseObjectRenamed("SubChannelApp",
                           SCMQuadPinMeshGenerator,
                           "06/30/2027 24:00",
                           SCMQuadAssemblyMeshGenerator);
registerMooseObjectRenamed("SubChannelApp",
                           QuadPinMeshGenerator,
                           "06/30/2027 24:00",
                           SCMQuadAssemblyMeshGenerator);

InputParameters
SCMQuadAssemblyMeshGenerator::validParams()
{
  InputParameters params = MeshGenerator::validParams();
  params.addClassDescription("Creates one mesh containing both 1D subchannels and 1D pins in a "
                             "square lattice arrangement");

  params.addRequiredParam<Real>("pitch", "Pitch [m]");
  params.addRequiredParam<Real>("pin_diameter", "Rod diameter [m]");
  params.addParam<Real>("unheated_length_entry", 0.0, "Unheated length at entry [m]");
  params.addRequiredParam<Real>("heated_length", "Heated length [m]");
  params.addParam<Real>("unheated_length_exit", 0.0, "Unheated length at exit [m]");

  params.addParam<std::vector<Real>>(
      "spacer_z", {}, "Axial location of spacers/vanes/mixing vanes [m]");
  params.addParam<std::vector<Real>>(
      "spacer_k", {}, "K-loss coefficient of spacers/vanes/mixing vanes [-]");

  params.addParam<std::vector<Real>>("z_blockage",
                                     std::vector<Real>({0.0, 0.0}),
                                     "Axial location of blockage (inlet, outlet) [m]");
  params.addParam<std::vector<unsigned int>>("index_blockage",
                                             std::vector<unsigned int>({0}),
                                             "Index of subchannels affected by blockage");
  params.addParam<std::vector<Real>>("reduction_blockage",
                                     std::vector<Real>({1.0}),
                                     "Area reduction of subchannels affected by blockage");
  params.addParam<std::vector<Real>>(
      "k_blockage", std::vector<Real>({0.0}), "Form loss coefficient of blocked subchannels");

  params.addParam<Real>("Kij", 0.5, "Lateral form loss coefficient [-]");
  params.addRequiredParam<unsigned int>("n_cells", "The number of cells in the axial direction");
  params.addRequiredParam<unsigned int>("nx", "Number of channels in the x direction [-]");
  params.addRequiredParam<unsigned int>("ny", "Number of channels in the y direction [-]");

  params.addRequiredParam<Real>(
      "side_gap",
      "The side gap, not to be confused with the gap between pins; this refers to the gap next "
      "to the duct or else the distance between the subchannel centroid and the duct wall. "
      "distance(edge pin center, duct wall) = pitch / 2 + side_gap [m]");

  params.addParam<unsigned int>("subchannel_block_id", 0, "Subchannel block id");
  params.addParam<unsigned int>("pin_block_id", 1, "Fuel Pin block id");

  return params;
}

SCMQuadAssemblyMeshGenerator::SCMQuadAssemblyMeshGenerator(const InputParameters & params)
  : MeshGenerator(params),
    _k_blockage(getParam<std::vector<Real>>("k_blockage")),
    _subchannel_block_id(getParam<unsigned int>("subchannel_block_id")),
    _pin_block_id(getParam<unsigned int>("pin_block_id"))
{
  _data.unheated_length_entry = getParam<Real>("unheated_length_entry");
  _data.heated_length = getParam<Real>("heated_length");
  _data.unheated_length_exit = getParam<Real>("unheated_length_exit");
  _data.spacer_z = getParam<std::vector<Real>>("spacer_z");
  _data.spacer_k = getParam<std::vector<Real>>("spacer_k");
  _data.z_blockage = getParam<std::vector<Real>>("z_blockage");
  _data.index_blockage = getParam<std::vector<unsigned int>>("index_blockage");
  _data.reduction_blockage = getParam<std::vector<Real>>("reduction_blockage");
  _data.kij = getParam<Real>("Kij");
  _data.pitch = getParam<Real>("pitch");
  _data.pin_diameter = getParam<Real>("pin_diameter");
  _data.n_cells = getParam<unsigned int>("n_cells");
  _data.nx = getParam<unsigned int>("nx");
  _data.ny = getParam<unsigned int>("ny");
  _data.n_channels = 0;
  _data.n_gaps = 0;
  _data.n_pins = 0;
  _data.side_gap = getParam<Real>("side_gap");

  const Real total_length =
      _data.unheated_length_entry + _data.heated_length + _data.unheated_length_exit;

  if (_data.n_cells == 0)
    paramError("n_cells", "The number of axial cells must be greater than zero");

  if (total_length <= 0.0)
    mooseError("Total bundle length must be greater than zero");

  if (_data.nx == 0 || _data.ny == 0)
    mooseError("The number of subchannels must be greater than zero in each direction");

  if (_data.nx < 2 && _data.ny < 2)
    mooseError("The number of subchannels cannot be less than 2 in both directions. "
               "Smallest assembly allowed is either 2X1 or 1X2.");

  _data.n_channels = _data.nx * _data.ny;
  _data.n_gaps = (_data.nx - 1) * _data.ny + (_data.ny - 1) * _data.nx;
  _data.n_pins = (_data.nx - 1) * (_data.ny - 1);

  if (_data.spacer_z.size() != _data.spacer_k.size())
    mooseError("Size of vector spacer_z should equal size of spacer_k");

  for (const auto spacer_z : _data.spacer_z)
    if (spacer_z < 0.0 || spacer_z > total_length)
      paramError("spacer_z", "Spacer locations must be between zero and total bundle length");

  if (_data.z_blockage.size() != 2)
    paramError("z_blockage", "Size of vector z_blockage must be 2");

  if (_data.z_blockage.front() > _data.z_blockage.back())
    paramError("z_blockage", "z_blockage inlet location must not exceed outlet location");

  if (!_data.index_blockage.empty() &&
      *std::max_element(_data.index_blockage.begin(), _data.index_blockage.end()) >
          (_data.n_channels - 1))
    paramError("index_blockage", "Blocked subchannel index exceeds valid subchannel range");

  if (!_data.reduction_blockage.empty() &&
      *std::max_element(_data.reduction_blockage.begin(), _data.reduction_blockage.end()) > 1.0)
    paramError("reduction_blockage", "Area reduction of blocked subchannels cannot exceed 1");

  if ((_data.index_blockage.size() > _data.n_channels) ||
      (_data.reduction_blockage.size() > _data.n_channels) ||
      (_k_blockage.size() > _data.n_channels))
    mooseError("Sizes of blockage-related vectors cannot exceed total number of subchannels");

  if ((_data.index_blockage.size() != _data.reduction_blockage.size()) ||
      (_data.index_blockage.size() != _k_blockage.size()) ||
      (_data.reduction_blockage.size() != _k_blockage.size()))
    mooseError("index_blockage, reduction_blockage, and k_blockage must have equal size");

  SubChannelMesh::generateZGrid(_data.unheated_length_entry,
                                _data.heated_length,
                                _data.unheated_length_exit,
                                _data.n_cells,
                                _data.z_grid);

  initializeChannelData();

  // Outer duct size, read by SCMQuadCoreMeshGenerator to check that assemblies placed in a core
  // do not overlap. The duct wall is pitch / 2 + side_gap from the outer subchannel centroids.
  declareMeshProperty<Real>("duct_size_x", (_data.nx - 1) * _data.pitch + 2.0 * _data.side_gap);
  declareMeshProperty<Real>("duct_size_y", (_data.ny - 1) * _data.pitch + 2.0 * _data.side_gap);
}

void
SCMQuadAssemblyMeshGenerator::initializeChannelData()
{
  // Defining the total length from 3 axial sections
  const Real L = _data.unheated_length_entry + _data.heated_length + _data.unheated_length_exit;

  // Defining the position of the spacer grid in the numerical solution array
  std::vector<int> spacer_cell;
  for (const auto & elem : _data.spacer_z)
    spacer_cell.emplace_back(std::round(elem * _data.n_cells / L));

  // Defining the arrays for axial resistances
  std::vector<Real> kgrid(_data.n_cells + 1, 0.0);
  _data.k_grid.resize(_data.n_channels, std::vector<Real>(_data.n_cells + 1));

  // Summing the spacer resistance to the 1D grid resistance array
  for (const auto index : index_range(spacer_cell))
    kgrid[spacer_cell[index]] += _data.spacer_k[index];

  // Creating the 2D grid resistance array
  for (const auto i : make_range(_data.n_channels))
    _data.k_grid[i] = kgrid;

  // Add blockage resistance to the 2D grid resistance array
  const Real dz = L / _data.n_cells;
  for (const auto i : make_range(_data.n_cells + 1))
    if ((dz * i >= _data.z_blockage.front() && dz * i <= _data.z_blockage.back()))
    {
      unsigned int index = 0;
      for (const auto & i_ch : _data.index_blockage)
      {
        _data.k_grid[i_ch][i] += _k_blockage[index];
        index++;
      }
    }

  // Defining the size of the maps
  _data.gap_to_chan_map.resize(_data.n_gaps);
  _data.gap_to_pin_map.resize(_data.n_gaps);
  _data.gapnodes.resize(_data.n_gaps);
  _data.chan_to_gap_map.resize(_data.n_channels);
  _data.chan_to_pin_map.resize(_data.n_channels);
  _data.pin_to_chan_map.resize(_data.n_pins);
  _data.sign_id_crossflow_map.resize(_data.n_channels);
  _data.gij_map.resize(_data.n_cells + 1);
  _data.subchannel_position.resize(_data.n_channels);

  for (const auto i : make_range(_data.n_channels))
  {
    _data.subchannel_position[i].reserve(3);
    for ([[maybe_unused]] const auto j : make_range(3u))
      _data.subchannel_position.at(i).push_back(0.0);
  }

  for (const auto iz : make_range(_data.n_cells + 1))
    _data.gij_map[iz].reserve(_data.n_gaps);

  // Defining the signs for positive and negative flows
  const Real positive_flow = 1.0;
  const Real negative_flow = -1.0;

  // Defining the subchannel types
  _data.subch_type.resize(_data.n_channels);
  for (const auto iy : make_range(_data.ny))
    for (const auto ix : make_range(_data.nx))
    {
      const unsigned int i_ch = _data.nx * iy + ix;
      const bool is_corner = (ix == 0 && iy == 0) || (ix == _data.nx - 1 && iy == 0) ||
                             (ix == 0 && iy == _data.ny - 1) ||
                             (ix == _data.nx - 1 && iy == _data.ny - 1);
      const bool is_edge = (ix == 0 || iy == 0 || ix == _data.nx - 1 || iy == _data.ny - 1);

      // Two channels side by side (a 1x2/2x1 grid) only occurs in verification cases; treat both
      // as CENTER. The smallest physical assembly is 2x2 subchannels around a single pin.
      if (_data.n_channels == 2)
        _data.subch_type[i_ch] = EChannelType::CENTER;
      else if (_data.n_channels == 4)
        _data.subch_type[i_ch] = EChannelType::CORNER;
      else if (is_corner)
        _data.subch_type[i_ch] = EChannelType::CORNER;
      else if (is_edge)
        _data.subch_type[i_ch] = EChannelType::EDGE;
      else
        _data.subch_type[i_ch] = EChannelType::CENTER;
    }

  /**
   * Build channel-gap connectivity directly from the rectilinear channel grid.
   *
   * Each gap separates exactly two neighboring channels. The east-west pass connects channels that
   * are adjacent in the x direction, and the north-south pass connects channels that are adjacent
   * in the y direction.
   * As each gap is created, both the reverse map (_data.gap_to_chan_map) and the forward channel
   * maps
   * (_data.chan_to_gap_map) are filled, and opposite crossflow signs are assigned to the two
   * channels.
   *
   * Boundary gaps use a half pin-to-pin spacing plus the duct side gap, while interior gaps use the
   * full pin-to-pin gap width.
   */
  unsigned int i_gap = 0;
  for (const auto iy : make_range(_data.ny))
    for (const auto ix : make_range(_data.nx - 1))
    {
      const unsigned int i_ch = _data.nx * iy + ix;
      const unsigned int j_ch = _data.nx * iy + (ix + 1);
      _data.gap_to_chan_map[i_gap] = {i_ch, j_ch};
      _data.chan_to_gap_map[i_ch].push_back(i_gap);
      _data.chan_to_gap_map[j_ch].push_back(i_gap);
      _data.sign_id_crossflow_map[i_ch].push_back(positive_flow);
      _data.sign_id_crossflow_map[j_ch].push_back(negative_flow);

      // Make a gap size map.
      if (iy == 0 || iy == _data.ny - 1)
        _data.gij_map[0].push_back((_data.pitch - _data.pin_diameter) / 2.0 + _data.side_gap);
      else
        _data.gij_map[0].push_back(_data.pitch - _data.pin_diameter);

      ++i_gap;
    }

  // Index the north-south gaps.
  for (const auto iy : make_range(_data.ny - 1))
    for (const auto ix : make_range(_data.nx))
    {
      const unsigned int i_ch = _data.nx * iy + ix;
      const unsigned int j_ch = _data.nx * (iy + 1) + ix;
      _data.gap_to_chan_map[i_gap] = {i_ch, j_ch};
      _data.chan_to_gap_map[i_ch].push_back(i_gap);
      _data.chan_to_gap_map[j_ch].push_back(i_gap);
      _data.sign_id_crossflow_map[i_ch].push_back(positive_flow);
      _data.sign_id_crossflow_map[j_ch].push_back(negative_flow);

      // Make a gap size map.
      if (ix == 0 || ix == _data.nx - 1)
        _data.gij_map[0].push_back((_data.pitch - _data.pin_diameter) / 2.0 + _data.side_gap);
      else
        _data.gij_map[0].push_back(_data.pitch - _data.pin_diameter);

      ++i_gap;
    }

  for (const auto iz : make_range(1u, _data.n_cells + 1))
    _data.gij_map[iz] = _data.gij_map[0];

  // Make pin to channel map.
  for (const auto iy : make_range(_data.ny - 1))
    for (const auto ix : make_range(_data.nx - 1))
    {
      const unsigned int i_pin = (_data.nx - 1) * iy + ix;
      const unsigned int i_chan_1 = _data.nx * iy + ix;
      const unsigned int i_chan_2 = _data.nx * (iy + 1) + ix;
      const unsigned int i_chan_3 = _data.nx * (iy + 1) + (ix + 1);
      const unsigned int i_chan_4 = _data.nx * iy + (ix + 1);

      _data.pin_to_chan_map[i_pin].push_back(i_chan_1);
      _data.pin_to_chan_map[i_pin].push_back(i_chan_2);
      _data.pin_to_chan_map[i_pin].push_back(i_chan_3);
      _data.pin_to_chan_map[i_pin].push_back(i_chan_4);
    }

  // Set the subchannel positions so that the center of the assembly is the zero point.
  for (const auto iy : make_range(_data.ny))
    for (const auto ix : make_range(_data.nx))
    {
      const unsigned int i_ch = _data.nx * iy + ix;
      const Real offset_x = (_data.nx - 1) * _data.pitch / 2.0;
      const Real offset_y = (_data.ny - 1) * _data.pitch / 2.0;
      _data.subchannel_position[i_ch][0] = _data.pitch * ix - offset_x;
      _data.subchannel_position[i_ch][1] = _data.pitch * iy - offset_y;
    }

  if (_data.n_pins > 0)
  {
    // Make channel to pin map.
    for (const auto iy : make_range(_data.ny)) // row
      for (const auto ix : make_range(_data.nx))
      {
        const unsigned int i_ch = _data.nx * iy + ix;

        // Corners contact 1/4 of one pin.
        if (iy == 0 && ix == 0)
          _data.chan_to_pin_map[i_ch].push_back((_data.nx - 1) * iy + ix);
        else if (iy == _data.ny - 1 && ix == 0)
          _data.chan_to_pin_map[i_ch].push_back((_data.nx - 1) * (iy - 1) + ix);
        else if (iy == 0 && ix == _data.nx - 1)
          _data.chan_to_pin_map[i_ch].push_back((_data.nx - 1) * iy + ix - 1);
        else if (iy == _data.ny - 1 && ix == _data.nx - 1)
          _data.chan_to_pin_map[i_ch].push_back((_data.nx - 1) * (iy - 1) + ix - 1);
        // Sides contact 1/4 of two pins.
        else if (iy == 0)
        {
          _data.chan_to_pin_map[i_ch].push_back((_data.nx - 1) * iy + ix);
          _data.chan_to_pin_map[i_ch].push_back((_data.nx - 1) * iy + ix - 1);
        }
        else if (iy == _data.ny - 1)
        {
          _data.chan_to_pin_map[i_ch].push_back((_data.nx - 1) * (iy - 1) + ix);
          _data.chan_to_pin_map[i_ch].push_back((_data.nx - 1) * (iy - 1) + ix - 1);
        }
        else if (ix == 0)
        {
          _data.chan_to_pin_map[i_ch].push_back((_data.nx - 1) * iy + ix);
          _data.chan_to_pin_map[i_ch].push_back((_data.nx - 1) * (iy - 1) + ix);
        }
        else if (ix == _data.nx - 1)
        {
          _data.chan_to_pin_map[i_ch].push_back((_data.nx - 1) * iy + ix - 1);
          _data.chan_to_pin_map[i_ch].push_back((_data.nx - 1) * (iy - 1) + ix - 1);
        }
        // Interior channels contact 1/4 of four pins.
        else
        {
          _data.chan_to_pin_map[i_ch].push_back((_data.nx - 1) * iy + ix);
          _data.chan_to_pin_map[i_ch].push_back((_data.nx - 1) * iy + ix - 1);
          _data.chan_to_pin_map[i_ch].push_back((_data.nx - 1) * (iy - 1) + ix);
          _data.chan_to_pin_map[i_ch].push_back((_data.nx - 1) * (iy - 1) + ix - 1);
        }
      }

    // Make gap to pin map.
    for (const auto ig : make_range(_data.n_gaps))
    {
      const auto i_ch = _data.gap_to_chan_map[ig].first;
      const auto j_ch = _data.gap_to_chan_map[ig].second;
      const auto & i_pins = _data.chan_to_pin_map[i_ch];
      const auto & j_pins = _data.chan_to_pin_map[j_ch];

      // Initialize with default values.
      _data.gap_to_pin_map[ig] = {10000, 10000};

      for (unsigned int i : i_pins)
        for (unsigned int j : j_pins)
          if (i == j)
          {
            if (_data.gap_to_pin_map[ig].first == 10000)
            {
              _data.gap_to_pin_map[ig].first = i;
              _data.gap_to_pin_map[ig].second = i;
            }
            else
              _data.gap_to_pin_map[ig].second = i;
          }
    }
  }

  // Reduce reserved memory in the channel-to-gap map.
  for (auto & gap : _data.chan_to_gap_map)
    gap.shrink_to_fit();

  // Reduce reserved memory in the channel-to-pin map.
  for (auto & pin : _data.chan_to_pin_map)
    pin.shrink_to_fit();

  // Reduce reserved memory in the pin-to-channel map.
  for (auto & pin : _data.pin_to_chan_map)
    pin.shrink_to_fit();
}

void
SCMQuadAssemblyMeshGenerator::buildSubchannelMesh(MeshBase & mesh_base,
                                                  BoundaryInfo & boundary_info)
{
  mesh_base.reserve_elem(mesh_base.n_elem() + _data.n_cells * _data.ny * _data.nx);
  mesh_base.reserve_nodes(mesh_base.n_nodes() + (_data.n_cells + 1) * _data.ny * _data.nx);

  _data.nodes.resize(_data.nx * _data.ny);

  const Real offset_x = (_data.nx - 1) * _data.pitch / 2.0;
  const Real offset_y = (_data.ny - 1) * _data.pitch / 2.0;

  // Add the points in the shape of a rectilinear grid. The grid is regular on the xy-plane with a
  // spacing of `pitch` between points. The grid along z is irregular to account for pin spacers.
  // Store pointers in the _data.nodes array so we can keep track of which points are in which
  // channels.
  dof_id_type node_id = mesh_base.n_nodes();
  for (const auto iy : make_range(_data.ny))
    for (const auto ix : make_range(_data.nx))
    {
      const unsigned int i_ch = _data.nx * iy + ix;
      _data.nodes[i_ch].reserve(_data.n_cells + 1);

      for (const auto iz : make_range(_data.n_cells + 1))
        _data.nodes[i_ch].push_back(mesh_base.add_point(
            Point(_data.pitch * ix - offset_x, _data.pitch * iy - offset_y, _data.z_grid[iz]),
            node_id++));
    }

  // Add the elements which in this case are 2-node edges that link each subchannel's nodes
  // vertically.
  dof_id_type elem_id = mesh_base.n_elem();
  for (const auto iy : make_range(_data.ny))
    for (const auto ix : make_range(_data.nx))
      for (const auto iz : make_range(_data.n_cells))
      {
        Elem * elem = mesh_base.add_elem(std::make_unique<Edge2>());
        elem->subdomain_id() = _subchannel_block_id;
        elem->set_id(elem_id++);

        const unsigned int i_ch = _data.nx * iy + ix;
        elem->set_node(0, _data.nodes[i_ch][iz]);
        elem->set_node(1, _data.nodes[i_ch][iz + 1]);

        if (iz == 0)
          boundary_info.add_side(elem, 0, 0);
        if (iz == _data.n_cells - 1)
          boundary_info.add_side(elem, 1, 1);
      }

  mesh_base.set_subdomain_name(_subchannel_block_id, "subchannel", true);
}

void
SCMQuadAssemblyMeshGenerator::buildPinMesh(MeshBase & mesh_base)
{
  mesh_base.reserve_elem(mesh_base.n_elem() + _data.n_cells * (_data.ny - 1) * (_data.nx - 1));
  mesh_base.reserve_nodes(mesh_base.n_nodes() +
                          (_data.n_cells + 1) * (_data.ny - 1) * (_data.nx - 1));

  _data.pin_nodes.resize((_data.nx - 1) * (_data.ny - 1));

  // Add the points in the shape of a rectilinear grid. The grid is regular on the xy-plane with a
  // spacing of `pitch` between points. The grid along z is also regular. Store pointers in the
  // _data.pin_nodes array so we can keep track of which points are in which pins.
  const Real offset_x = (_data.nx - 2) * _data.pitch / 2.0;
  const Real offset_y = (_data.ny - 2) * _data.pitch / 2.0;

  dof_id_type node_id = mesh_base.n_nodes();
  for (const auto iy : make_range(_data.ny - 1))
    for (const auto ix : make_range(_data.nx - 1))
    {
      const unsigned int i_pin = (_data.nx - 1) * iy + ix;
      _data.pin_nodes[i_pin].reserve(_data.n_cells + 1);

      for (const auto iz : make_range(_data.n_cells + 1))
        _data.pin_nodes[i_pin].push_back(mesh_base.add_point(
            Point(_data.pitch * ix - offset_x, _data.pitch * iy - offset_y, _data.z_grid[iz]),
            node_id++));
    }

  // Add the elements which in this case are 2-node edges that link each pin's nodes vertically.
  dof_id_type elem_id = mesh_base.n_elem();
  for (const auto iy : make_range(_data.ny - 1))
    for (const auto ix : make_range(_data.nx - 1))
      for (const auto iz : make_range(_data.n_cells))
      {
        Elem * elem = mesh_base.add_elem(std::make_unique<Edge2>());
        elem->subdomain_id() = _pin_block_id;
        elem->set_id(elem_id++);

        const unsigned int i_pin = (_data.nx - 1) * iy + ix;
        elem->set_node(0, _data.pin_nodes[i_pin][iz]);
        elem->set_node(1, _data.pin_nodes[i_pin][iz + 1]);
      }

  mesh_base.set_subdomain_name(_pin_block_id, "fuel_pins", true);
}

void
SCMQuadAssemblyMeshGenerator::transferMetadata(QuadSubChannelMesh & sch_mesh)
{
  // Move the metadata into QuadSubChannelMesh.
  sch_mesh._assemblies[0] = _data;
  sch_mesh._duct_mesh_exist = false;
  sch_mesh._pin_mesh_exist = (_data.n_pins > 0);
}

std::unique_ptr<MeshBase>
SCMQuadAssemblyMeshGenerator::generate()
{
  auto mesh_base = buildMeshBaseObject();
  BoundaryInfo & boundary_info = mesh_base->get_boundary_info();

  mesh_base->set_spatial_dimension(3);

  buildSubchannelMesh(*mesh_base, boundary_info);

  if (_data.n_pins > 0)
    buildPinMesh(*mesh_base);

  boundary_info.sideset_name(0) = "inlet";
  boundary_info.sideset_name(1) = "outlet";
  boundary_info.nodeset_name(0) = "inlet";
  boundary_info.nodeset_name(1) = "outlet";

  mesh_base->prepare_for_use();

  auto & sch_mesh = cast_ref<QuadSubChannelMesh &>(*_mesh);
  transferMetadata(sch_mesh);
  sch_mesh.computeGapCenterDistances();
  sch_mesh.computeAssemblyHydraulicParameters();

  return mesh_base;
}
