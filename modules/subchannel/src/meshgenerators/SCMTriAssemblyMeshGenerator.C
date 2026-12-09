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

  //  compute the hex mesh variables
  // -------------------------------------------
  // x coordinate for the first position
  Real x0 = 0.0;
  // y coordinate for the first position
  Real y0 = 0.0;
  // x coordinate for the second position
  Real x1 = 0.0;
  // y coordinate for the second position dummy variable
  Real y1 = 0.0;
  // dummy variable
  Real a1 = 0.0;
  // dummy variable
  Real a2 = 0.0;
  // average x coordinate
  Real avg_coor_x = 0.0;
  // average y coordinate
  Real avg_coor_y = 0.0;
  // distance between two points
  Real dist = 0.0;
  // distance between two points
  Real dist0 = 0.0;
  // integer counter
  unsigned int kgap = 0;
  // dummy integer
  unsigned int icorner = 0;
  // used to defined global direction of the cross_flow_map coefficients for each subchannel and gap
  const Real positive_flow = 1.0;
  // used to defined global direction of the cross_flow_map coefficients for each subchannel and gap
  const Real negative_flow = -1.0;
  // the indicator used while setting _data.gap_to_chan_map array
  std::vector<std::pair<unsigned int, unsigned int>> gap_fill;
  TriSubChannelMesh::pinPositions(_data.pin_position, _data.n_rings, _data.pitch, Point(0, 0));
  _data.npins = _data.pin_position.size();
  // assign the pins to the corresponding rings
  unsigned int k = 0; // initialize the fuel Pin counter index
  _data.pins_in_rings.resize(_data.n_rings);
  _data.pins_in_rings[0].push_back(k++);
  for (const auto i : make_range(1u, _data.n_rings))
    for ([[maybe_unused]] const auto j : make_range(i * 6))
      _data.pins_in_rings[i].push_back(k++);
  //  Given the number of pins and number of fuel Pin rings, the number of subchannels can be
  //  computed as follows:
  unsigned int chancount = 0.0;
  // Summing internal channels
  for (const auto j : make_range(_data.n_rings - 1))
    chancount += j * 6;
  // Adding external channels to the total count
  _data.n_channels = chancount + _data.npins - 1 + (_data.n_rings - 1) * 6 + 6;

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

  _data.chan_to_pin_map.resize(_data.n_channels);
  _data.pin_to_chan_map.resize(_data.npins);
  _data.subch_type.resize(_data.n_channels);
  _data.n_gaps = _data.n_channels + _data.npins - 1; /// initial assignment
  _data.gap_to_chan_map.resize(_data.n_gaps);
  _data.gap_to_pin_map.resize(_data.n_gaps);
  gap_fill.resize(_data.n_gaps);
  _data.chan_to_gap_map.resize(_data.n_channels);
  _data.gap_pairs_sf.resize(_data.n_channels);
  _data.chan_pairs_sf.resize(_data.n_channels);
  _data.gij_map.resize(_data.n_cells + 1);
  _data.sign_id_crossflow_map.resize(_data.n_channels);
  _data.gap_type.resize(_data.n_gaps);
  _data.subchannel_position.resize(_data.n_channels);

  for (const auto i : make_range(_data.n_channels))
  {
    _data.chan_to_pin_map[i].reserve(3);
    _data.chan_to_gap_map[i].reserve(3);
    _data.sign_id_crossflow_map[i].reserve(3);
    _data.subchannel_position[i].reserve(3);
    for ([[maybe_unused]] const auto j : make_range(3u))
    {
      _data.sign_id_crossflow_map.at(i).push_back(positive_flow);
      _data.subchannel_position.at(i).push_back(0.0);
    }
  }

  for (const auto iz : make_range(_data.n_cells + 1))
  {
    _data.gij_map[iz].reserve(_data.n_gaps);
  }

  for (const auto i : make_range(_data.npins))
    _data.pin_to_chan_map[i].reserve(6);

  // create the subchannels
  k = 0; // initialize the subchannel counter index
  kgap = 0;
  // for each ring we trace the subchannels by pairing up to neighbor pins and looking for the third
  // Pin at inner or outer ring compared to the current ring.
  for (const auto i : make_range(1u, _data.n_rings))
  {
    // find the closest Pin at back ring
    for (const auto j : index_range(_data.pins_in_rings[i]))
    {
      if (j == _data.pins_in_rings[i].size() - 1)
      {
        _data.chan_to_pin_map[k].push_back(_data.pins_in_rings[i][j]);
        _data.chan_to_pin_map[k].push_back(_data.pins_in_rings[i][0]);
        avg_coor_x = 0.5 * (_data.pin_position[_data.pins_in_rings[i][j]](0) +
                            _data.pin_position[_data.pins_in_rings[i][0]](0));
        avg_coor_y = 0.5 * (_data.pin_position[_data.pins_in_rings[i][j]](1) +
                            _data.pin_position[_data.pins_in_rings[i][0]](1));
        _data.gap_to_pin_map[kgap].first = _data.pins_in_rings[i][0];
        _data.gap_to_pin_map[kgap].second = _data.pins_in_rings[i][j];
        _data.gap_type[kgap] = EChannelType::CENTER;
        kgap = kgap + 1;
      }
      else
      {
        _data.chan_to_pin_map[k].push_back(_data.pins_in_rings[i][j]);
        _data.chan_to_pin_map[k].push_back(_data.pins_in_rings[i][j + 1]);
        avg_coor_x = 0.5 * (_data.pin_position[_data.pins_in_rings[i][j]](0) +
                            _data.pin_position[_data.pins_in_rings[i][j + 1]](0));
        avg_coor_y = 0.5 * (_data.pin_position[_data.pins_in_rings[i][j]](1) +
                            _data.pin_position[_data.pins_in_rings[i][j + 1]](1));
        _data.gap_to_pin_map[kgap].first = _data.pins_in_rings[i][j];
        _data.gap_to_pin_map[kgap].second = _data.pins_in_rings[i][j + 1];
        _data.gap_type[kgap] = EChannelType::CENTER;
        kgap = kgap + 1;
      }

      dist0 = 1.0e+5;

      _data.chan_to_pin_map[k].push_back(_data.pins_in_rings[i - 1][0]);
      unsigned int l0 = 0;

      for (const auto l : index_range(_data.pins_in_rings[i - 1]))
      {
        dist = std::sqrt(pow(_data.pin_position[_data.pins_in_rings[i - 1][l]](0) - avg_coor_x, 2) +
                         pow(_data.pin_position[_data.pins_in_rings[i - 1][l]](1) - avg_coor_y, 2));

        if (dist < dist0)
        {
          _data.chan_to_pin_map[k][2] = _data.pins_in_rings[i - 1][l];
          l0 = l;
          dist0 = dist;
        } // if
      } // l

      _data.gap_to_pin_map[kgap].first = _data.pins_in_rings[i][j];
      _data.gap_to_pin_map[kgap].second = _data.pins_in_rings[i - 1][l0];
      _data.gap_type[kgap] = EChannelType::CENTER;
      kgap = kgap + 1;
      _data.subch_type[k] = EChannelType::CENTER;
      k = k + 1;
    } // for j

    // find the closest Pin at front ring
    for (const auto j : index_range(_data.pins_in_rings[i]))
    {
      if (j == _data.pins_in_rings[i].size() - 1)
      {
        _data.chan_to_pin_map[k].push_back(_data.pins_in_rings[i][j]);
        _data.chan_to_pin_map[k].push_back(_data.pins_in_rings[i][0]);
        avg_coor_x = 0.5 * (_data.pin_position[_data.pins_in_rings[i][j]](0) +
                            _data.pin_position[_data.pins_in_rings[i][0]](0));
        avg_coor_y = 0.5 * (_data.pin_position[_data.pins_in_rings[i][j]](1) +
                            _data.pin_position[_data.pins_in_rings[i][0]](1));
      }
      else
      {
        _data.chan_to_pin_map[k].push_back(_data.pins_in_rings[i][j]);
        _data.chan_to_pin_map[k].push_back(_data.pins_in_rings[i][j + 1]);
        avg_coor_x = 0.5 * (_data.pin_position[_data.pins_in_rings[i][j]](0) +
                            _data.pin_position[_data.pins_in_rings[i][j + 1]](0));
        avg_coor_y = 0.5 * (_data.pin_position[_data.pins_in_rings[i][j]](1) +
                            _data.pin_position[_data.pins_in_rings[i][j + 1]](1));
      }

      // if the outermost ring, set the edge subchannels first... then the corner subchannels
      if (i == _data.n_rings - 1)
      {
        // add  edges
        _data.subch_type[k] = EChannelType::EDGE; // an edge subchannel is created
        _data.gap_to_pin_map[kgap].first = _data.pins_in_rings[i][j];
        _data.gap_to_pin_map[kgap].second = _data.pins_in_rings[i][j];
        _data.gap_type[kgap] = EChannelType::EDGE;
        _data.chan_to_gap_map[k].push_back(kgap);
        kgap = kgap + 1;
        k = k + 1;

        if (j % i == 0)
        {
          // generate a corner subchannel, generate the additional gap and fix chan_to_gap_map
          _data.gap_to_pin_map[kgap].first = _data.pins_in_rings[i][j];
          _data.gap_to_pin_map[kgap].second = _data.pins_in_rings[i][j];
          _data.gap_type[kgap] = EChannelType::CORNER;

          // corner subchannel
          _data.chan_to_pin_map[k].push_back(_data.pins_in_rings[i][j]);
          _data.chan_to_gap_map[k].push_back(kgap - 1);
          _data.chan_to_gap_map[k].push_back(kgap);
          _data.subch_type[k] = EChannelType::CORNER;

          kgap = kgap + 1;
          k = k + 1;
        }
        // if not the outer most ring
      }
      else
      {
        dist0 = 1.0e+5;
        unsigned int l0 = 0;
        _data.chan_to_pin_map[k].push_back(_data.pins_in_rings[i + 1][0]);
        for (const auto l : index_range(_data.pins_in_rings[i + 1]))
        {
          dist =
              std::sqrt(pow(_data.pin_position[_data.pins_in_rings[i + 1][l]](0) - avg_coor_x, 2) +
                        pow(_data.pin_position[_data.pins_in_rings[i + 1][l]](1) - avg_coor_y, 2));
          if (dist < dist0)
          {
            _data.chan_to_pin_map[k][2] = _data.pins_in_rings[i + 1][l];
            dist0 = dist;
            l0 = l;
          } // if
        } // l

        _data.gap_to_pin_map[kgap].first = _data.pins_in_rings[i][j];
        _data.gap_to_pin_map[kgap].second = _data.pins_in_rings[i + 1][l0];
        _data.gap_type[kgap] = EChannelType::CENTER;
        kgap = kgap + 1;
        _data.subch_type[k] = EChannelType::CENTER;
        k = k + 1;
      } // if
    } // for j
  } // for i

  // Constructing pins to channels mao
  for (const auto loc_rod : make_range(_data.npins))
  {
    for (const auto i : make_range(_data.n_channels))
    {
      bool rod_in_sc = false;
      for (unsigned int j : _data.chan_to_pin_map[i])
      {
        if (j == loc_rod)
          rod_in_sc = true;
      }
      if (rod_in_sc)
      {
        _data.pin_to_chan_map[loc_rod].push_back(i);
      }
    }
  }

  /**
   * Build channel-gap connectivity from the channel-pin and gap-pin maps.
   *
   * Center channels are bounded by three center gaps connecting their three pin pairs. Edge
   * channels are bounded by one center gap between their two pins and two perimeter gaps along the
   * duct. Corner channels are bounded by the two perimeter gaps that meet at the corner pin.
   *
   * For a two-ring assembly every outer-ring pin is a corner pin. Consequently an edge channel can
   * find a corner channel at both of its endpoint pins. The edge still owns only three local gap
   * entries, matching _data.sign_id_crossflow_map and the reverse _data.gap_to_chan_map
   * construction below, so the second corner lookup is skipped once those three entries are already
   * present.
   */
  for (const auto i : make_range(_data.n_channels))
  {
    if (_data.subch_type[i] == EChannelType::CENTER)
    {
      for (const auto j : make_range(_data.n_gaps))
      {
        if (_data.gap_type[j] == EChannelType::CENTER)
        {
          if (((_data.chan_to_pin_map[i][0] == _data.gap_to_pin_map[j].first) &&
               (_data.chan_to_pin_map[i][1] == _data.gap_to_pin_map[j].second)) ||
              ((_data.chan_to_pin_map[i][0] == _data.gap_to_pin_map[j].second) &&
               (_data.chan_to_pin_map[i][1] == _data.gap_to_pin_map[j].first)))
          {
            _data.chan_to_gap_map[i].push_back(j);
          }

          if (((_data.chan_to_pin_map[i][0] == _data.gap_to_pin_map[j].first) &&
               (_data.chan_to_pin_map[i][2] == _data.gap_to_pin_map[j].second)) ||
              ((_data.chan_to_pin_map[i][0] == _data.gap_to_pin_map[j].second) &&
               (_data.chan_to_pin_map[i][2] == _data.gap_to_pin_map[j].first)))
          {
            _data.chan_to_gap_map[i].push_back(j);
          }

          if (((_data.chan_to_pin_map[i][1] == _data.gap_to_pin_map[j].first) &&
               (_data.chan_to_pin_map[i][2] == _data.gap_to_pin_map[j].second)) ||
              ((_data.chan_to_pin_map[i][1] == _data.gap_to_pin_map[j].second) &&
               (_data.chan_to_pin_map[i][2] == _data.gap_to_pin_map[j].first)))
          {
            _data.chan_to_gap_map[i].push_back(j);
          }
        }
      } // for j
    }
    else if (_data.subch_type[i] == EChannelType::EDGE)
    {
      for (const auto j : make_range(_data.n_gaps))
      {
        if (_data.gap_type[j] == EChannelType::CENTER)
        {
          if (((_data.chan_to_pin_map[i][0] == _data.gap_to_pin_map[j].first) &&
               (_data.chan_to_pin_map[i][1] == _data.gap_to_pin_map[j].second)) ||
              ((_data.chan_to_pin_map[i][0] == _data.gap_to_pin_map[j].second) &&
               (_data.chan_to_pin_map[i][1] == _data.gap_to_pin_map[j].first)))
          {
            _data.chan_to_gap_map[i].push_back(j);
          }
        }
      }

      icorner = 0;
      for (const auto k : make_range(_data.n_channels))
      {
        if (_data.subch_type[k] == EChannelType::CORNER &&
            _data.chan_to_pin_map[i][1] == _data.chan_to_pin_map[k][0])
        {
          _data.chan_to_gap_map[i].push_back(_data.chan_to_gap_map[k][1]);
          icorner = 1;
          break;
        } // if
      } // for

      // Check whether the edge channel's first pin is also a corner pin. This second corner lookup
      // is only needed while the edge channel still needs another perimeter gap.
      if (_data.chan_to_gap_map[i].size() < 3)
      {
        for (const auto k : make_range(_data.n_channels))
        {
          if (_data.subch_type[k] == EChannelType::CORNER &&
              _data.chan_to_pin_map[i][0] == _data.chan_to_pin_map[k][0])
          {
            _data.chan_to_gap_map[i].push_back(_data.chan_to_gap_map[k][1] + 1);
            icorner = 1;
            break;
          }
        }
      }

      if (icorner == 0)
      {
        _data.chan_to_gap_map[i].push_back(_data.chan_to_gap_map[i][0] + 1);
      }
    }
  }

  // find gap_to_chan_map pair
  for (const auto j : make_range(_data.n_gaps))
  {
    for (const auto i : make_range(_data.n_channels))
    {
      if (_data.subch_type[i] == EChannelType::CENTER || _data.subch_type[i] == EChannelType::EDGE)
      {
        if ((j == _data.chan_to_gap_map[i][0]) || (j == _data.chan_to_gap_map[i][1]) ||
            (j == _data.chan_to_gap_map[i][2]))
        {
          if (_data.gap_to_chan_map[j].first == 0 && gap_fill[j].first == 0)
          {
            _data.gap_to_chan_map[j].first = i;
            gap_fill[j].first = 1;
          }
          else if (_data.gap_to_chan_map[j].second == 0 && gap_fill[j].second == 0)
          {
            _data.gap_to_chan_map[j].second = i;
            gap_fill[j].second = 1;
          }
          else
          {
          }
        }
      }
      else if (_data.subch_type[i] == EChannelType::CORNER)
      {
        if ((j == _data.chan_to_gap_map[i][0]) || (j == _data.chan_to_gap_map[i][1]))
        {
          if (_data.gap_to_chan_map[j].first == 0 && gap_fill[j].first == 0)
          {
            _data.gap_to_chan_map[j].first = i;
            gap_fill[j].first = 1;
          }
          else if (_data.gap_to_chan_map[j].second == 0 && gap_fill[j].second == 0)
          {
            _data.gap_to_chan_map[j].second = i;
            gap_fill[j].second = 1;
          }
          else
          {
          }
        }
      }
    } // i
  } // j

  for (const auto k : make_range(_data.n_channels))
  {
    if (_data.subch_type[k] == EChannelType::EDGE)
    {
      _data.gap_pairs_sf[k].first = _data.chan_to_gap_map[k][0];
      _data.gap_pairs_sf[k].second = _data.chan_to_gap_map[k][2];
      auto k1 = _data.gap_pairs_sf[k].first;
      auto k2 = _data.gap_pairs_sf[k].second;
      if (_data.gap_to_chan_map[k1].first == k)
      {
        _data.chan_pairs_sf[k].first = _data.gap_to_chan_map[k1].second;
      }
      else
      {
        _data.chan_pairs_sf[k].first = _data.gap_to_chan_map[k1].first;
      }

      if (_data.gap_to_chan_map[k2].first == k)
      {
        _data.chan_pairs_sf[k].second = _data.gap_to_chan_map[k2].second;
      }
      else
      {
        _data.chan_pairs_sf[k].second = _data.gap_to_chan_map[k2].first;
      }
    }
    else if (_data.subch_type[k] == EChannelType::CORNER)
    {
      _data.gap_pairs_sf[k].first = _data.chan_to_gap_map[k][1];
      _data.gap_pairs_sf[k].second = _data.chan_to_gap_map[k][0];

      auto k1 = _data.gap_pairs_sf[k].first;
      auto k2 = _data.gap_pairs_sf[k].second;

      if (_data.gap_to_chan_map[k1].first == k)
      {
        _data.chan_pairs_sf[k].first = _data.gap_to_chan_map[k1].second;
      }
      else
      {
        _data.chan_pairs_sf[k].first = _data.gap_to_chan_map[k1].first;
      }

      if (_data.gap_to_chan_map[k2].first == k)
      {
        _data.chan_pairs_sf[k].second = _data.gap_to_chan_map[k2].second;
      }
      else
      {
        _data.chan_pairs_sf[k].second = _data.gap_to_chan_map[k2].first;
      }
    }
  }

  // set the _data.gij_map
  for (const auto iz : make_range(_data.n_cells + 1))
  {
    for (const auto i_gap : make_range(_data.n_gaps))
    {
      if (_data.gap_type[i_gap] == EChannelType::CENTER)
      {
        _data.gij_map[iz].push_back(_data.pitch - _data.pin_diameter);
      }
      else if (_data.gap_type[i_gap] == EChannelType::EDGE ||
               _data.gap_type[i_gap] == EChannelType::CORNER)
      {
        _data.gij_map[iz].push_back(_data.duct_to_pin_gap);
      }
    }
  }

  for (const auto i : make_range(_data.n_channels))
  {
    if (_data.subch_type[i] == EChannelType::CENTER || _data.subch_type[i] == EChannelType::EDGE)
    {
      for (const auto k : make_range(3u))
      {
        for (const auto j : make_range(_data.n_gaps))
        {
          if (_data.chan_to_gap_map[i][k] == j && i == _data.gap_to_chan_map[j].first)
          {
            if (i > _data.gap_to_chan_map[j].second)
            {
              _data.sign_id_crossflow_map[i][k] = negative_flow;
            }
            else
            {
              _data.sign_id_crossflow_map[i][k] = positive_flow;
            }
          }
          else if (_data.chan_to_gap_map[i][k] == j && i == _data.gap_to_chan_map[j].second)
          {
            if (i > _data.gap_to_chan_map[j].first)
            {
              _data.sign_id_crossflow_map[i][k] = negative_flow;
            }
            else
            {
              _data.sign_id_crossflow_map[i][k] = positive_flow;
            }
          }
        } // j
      } // k
    }
    else if (_data.subch_type[i] == EChannelType::CORNER)
    {
      for (const auto k : make_range(2u))
      {
        for (const auto j : make_range(_data.n_gaps))
        {
          if (_data.chan_to_gap_map[i][k] == j && i == _data.gap_to_chan_map[j].first)
          {
            if (i > _data.gap_to_chan_map[j].second)
            {
              _data.sign_id_crossflow_map[i][k] = negative_flow;
            }
            else
            {
              _data.sign_id_crossflow_map[i][k] = positive_flow;
            }
          }
          else if (_data.chan_to_gap_map[i][k] == j && i == _data.gap_to_chan_map[j].second)
          {
            if (i > _data.gap_to_chan_map[j].first)
            {
              _data.sign_id_crossflow_map[i][k] = negative_flow;
            }
            else
            {
              _data.sign_id_crossflow_map[i][k] = positive_flow;
            }
          }
        } // j
      } // k
    } // subch_type =2
  } // i

  // set the subchannel positions
  for (const auto i : make_range(_data.n_channels))
  {
    if (_data.subch_type[i] == EChannelType::CENTER)
    {
      _data.subchannel_position[i][0] = (_data.pin_position[_data.chan_to_pin_map[i][0]](0) +
                                         _data.pin_position[_data.chan_to_pin_map[i][1]](0) +
                                         _data.pin_position[_data.chan_to_pin_map[i][2]](0)) /
                                        3.0;
      _data.subchannel_position[i][1] = (_data.pin_position[_data.chan_to_pin_map[i][0]](1) +
                                         _data.pin_position[_data.chan_to_pin_map[i][1]](1) +
                                         _data.pin_position[_data.chan_to_pin_map[i][2]](1)) /
                                        3.0;
    }
    else if (_data.subch_type[i] == EChannelType::EDGE)
    {
      for (const auto j : make_range(_data.n_channels))
      {
        if (_data.subch_type[j] == EChannelType::CENTER &&
            ((_data.chan_to_pin_map[i][0] == _data.chan_to_pin_map[j][0] &&
              _data.chan_to_pin_map[i][1] == _data.chan_to_pin_map[j][1]) ||
             (_data.chan_to_pin_map[i][0] == _data.chan_to_pin_map[j][1] &&
              _data.chan_to_pin_map[i][1] == _data.chan_to_pin_map[j][0])))
        {
          x0 = _data.pin_position[_data.chan_to_pin_map[j][2]](0);
          y0 = _data.pin_position[_data.chan_to_pin_map[j][2]](1);
        }
        else if (_data.subch_type[j] == EChannelType::CENTER &&
                 ((_data.chan_to_pin_map[i][0] == _data.chan_to_pin_map[j][0] &&
                   _data.chan_to_pin_map[i][1] == _data.chan_to_pin_map[j][2]) ||
                  (_data.chan_to_pin_map[i][0] == _data.chan_to_pin_map[j][2] &&
                   _data.chan_to_pin_map[i][1] == _data.chan_to_pin_map[j][0])))
        {
          x0 = _data.pin_position[_data.chan_to_pin_map[j][1]](0);
          y0 = _data.pin_position[_data.chan_to_pin_map[j][1]](1);
        }
        else if (_data.subch_type[j] == EChannelType::CENTER &&
                 ((_data.chan_to_pin_map[i][0] == _data.chan_to_pin_map[j][1] &&
                   _data.chan_to_pin_map[i][1] == _data.chan_to_pin_map[j][2]) ||
                  (_data.chan_to_pin_map[i][0] == _data.chan_to_pin_map[j][2] &&
                   _data.chan_to_pin_map[i][1] == _data.chan_to_pin_map[j][1])))
        {
          x0 = _data.pin_position[_data.chan_to_pin_map[j][0]](0);
          y0 = _data.pin_position[_data.chan_to_pin_map[j][0]](1);
        }
        x1 = 0.5 * (_data.pin_position[_data.chan_to_pin_map[i][0]](0) +
                    _data.pin_position[_data.chan_to_pin_map[i][1]](0));
        y1 = 0.5 * (_data.pin_position[_data.chan_to_pin_map[i][0]](1) +
                    _data.pin_position[_data.chan_to_pin_map[i][1]](1));
        a1 = _data.pin_diameter / 2.0 + _data.duct_to_pin_gap / 2.0;
        a2 = std::sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0)) + a1;
        _data.subchannel_position[i][0] = (a2 * x1 - a1 * x0) / (a2 - a1);
        _data.subchannel_position[i][1] = (a2 * y1 - a1 * y0) / (a2 - a1);
      } // j
    }
    else if (_data.subch_type[i] == EChannelType::CORNER)
    {
      x0 = _data.pin_position[0](0);
      y0 = _data.pin_position[0](1);
      x1 = _data.pin_position[_data.chan_to_pin_map[i][0]](0);
      y1 = _data.pin_position[_data.chan_to_pin_map[i][0]](1);
      a1 = _data.pin_diameter / 2.0 + _data.duct_to_pin_gap / 2.0;
      a2 = std::sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0)) + a1;
      _data.subchannel_position[i][0] = (a2 * x1 - a1 * x0) / (a2 - a1);
      _data.subchannel_position[i][1] = (a2 * y1 - a1 * y0) / (a2 - a1);
    }
  }

  // Reduce reserved memory in the channel-to-gap map.
  for (auto & gap : _data.chan_to_gap_map)
  {
    gap.shrink_to_fit();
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
  sch_mesh.computeGapCenterDistances();
  sch_mesh.computeAssemblyHydraulicParameters();

  return mesh_base;
}
