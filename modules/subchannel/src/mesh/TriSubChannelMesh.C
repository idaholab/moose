//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "TriSubChannelMesh.h"
#include <cmath>
#include "libmesh/node.h"

registerMooseObject("SubChannelApp", TriSubChannelMesh);

InputParameters
TriSubChannelMesh::validParams()
{
  InputParameters params = SubChannelMesh::validParams();
  params.addClassDescription("Creates an subchannel mesh container for one or more assemblies "
                             "in a triangular lattice arrangement");
  return params;
}

TriSubChannelMesh::TriSubChannelMesh(const InputParameters & params)
  : SubChannelMesh(params), _assemblies(1)
{
}

TriSubChannelMesh::TriSubChannelMesh(const TriSubChannelMesh & other_mesh)
  : SubChannelMesh(other_mesh), _assemblies(other_mesh._assemblies)
{
}

Node *
TriSubChannelMesh::getChannelNode(unsigned int i_chan, unsigned int iz, unsigned int assembly) const
{
  return _assemblies[assembly].nodes[i_chan][iz];
}

Node *
TriSubChannelMesh::getPinNode(unsigned int i_pin, unsigned int iz, unsigned int assembly) const
{
  return _assemblies[assembly].pin_nodes[i_pin][iz];
}

std::unique_ptr<MooseMesh>
TriSubChannelMesh::safeClone() const
{
  return _app.getFactory().copyConstruct(*this);
}

unsigned int
TriSubChannelMesh::getSubchannelIndexFromPoint(const Point & p, unsigned int assembly) const
{
  /// Function that returns the subchannel index given a point
  return this->channelIndex(p, assembly);
}

unsigned int
TriSubChannelMesh::channelIndex(const Point & p_global, unsigned int assembly) const
{
  const auto & a = _assemblies[assembly];
  // The lookup below is written for an assembly centered at the origin
  const Point p = p_global - a.center;
  /// Function that returns the subchannel index given a point
  /// Determining a channel index given a point
  /// Looping over all subchannels to determine the closest one to the point
  /// Special treatment for edge and corner subchannels since deformed elements may lead to wrong transfers

  // Distances to determine the closest subchannel
  Real distance0 = 1.0e+8; // Dummy distance to keep updating the closes distance found
  Real distance1;          // Distance to be updated with the current subchannel distance
  unsigned int j = 0;      // Index to keep track of the closest point to subchannel

  // Projecting point into hexahedral coordinated to determine if the point belongs to a center
  // subchannel
  Real distance_outer_ring = a.flat_to_flat / 2 - a.duct_to_pin_gap - a.pin_diameter / 2;
  Real channel_distance = std::sqrt(std::pow(p(0), 2) + std::pow(p(1), 2));
  Real angle = std::abs(std::atan2(p(1), p(0)));
  Real projection_angle =
      angle - libMesh::pi / 6 - std::trunc(angle / (libMesh::pi / 3)) * (libMesh::pi / 3);
  channel_distance = channel_distance * std::cos(projection_angle);

  // Projecting point on top edge to determine if the point is a corner or edge subchannel by x
  // coordinate
  Real loc_angle = std::atan2(p(1), p(0));
  if (loc_angle < 0.0)
    loc_angle += 2 * libMesh::pi;
  Real rem_ang = std::trunc(loc_angle / (libMesh::pi / 3)) * (libMesh::pi / 3) - libMesh::pi / 3;
  Real x_coord_new = (std::cos(-rem_ang) * p(0) - std::sin(-rem_ang) * p(1));
  Real x_lim = (a.n_rings - 1) * a.pitch / 2.0;

  // looping over all channels
  for (const auto i : make_range(a.n_channels))
  {
    // Distance from the point to subchannel
    distance1 = std::sqrt(std::pow((p(0) - a.subchannel_position[i][0]), 2.0) +
                          std::pow((p(1) - a.subchannel_position[i][1]), 2.0));

    // If subchannel belongs to center ring
    if (channel_distance < distance_outer_ring)
    {
      if ((distance1 < distance0) && (a.subch_type[i] == EChannelType::CENTER))
      {
        j = i;
        distance0 = distance1;
      } // if
    } // if
    // If subchannel belongs to outer ring
    else
    {
      if ((distance1 < distance0) &&
          (a.subch_type[i] == EChannelType::EDGE || a.subch_type[i] == EChannelType::CORNER))
      {
        if (((x_coord_new > x_lim) || (x_coord_new < -x_lim)) &&
            a.subch_type[i] == EChannelType::CORNER)
        {
          j = i;
          distance0 = distance1;
        } // if
        else if ((x_coord_new <= x_lim && x_coord_new >= -x_lim) &&
                 a.subch_type[i] == EChannelType::EDGE)
        {
          j = i;
          distance0 = distance1;
        }
      }
    }
  }
  return j;
}

void
TriSubChannelMesh::buildMesh()
{
}

void
TriSubChannelMesh::computeAssemblyHydraulicParameters(unsigned int assembly)
{
  auto & a = _assemblies[assembly];
  a.assembly_flow_area = 0.0;
  a.assembly_wetted_perimeter = 0.0;
  a.assembly_hydraulic_diameter = 0.0;

  const Real z = a.z_grid.empty() ? 0.0 : a.z_grid.front();

  for (const auto i_ch : make_range(a.n_channels))
  {
    a.assembly_flow_area += getSubchannelFlowArea(i_ch, z, assembly);
    a.assembly_wetted_perimeter += getSubchannelWettedPerimeter(i_ch, assembly);
  }

  if (a.assembly_wetted_perimeter == 0.0)
    mooseError(name(), ": Assembly wetted perimeter is zero; cannot compute hydraulic diameter.");

  a.assembly_hydraulic_diameter = 4.0 * a.assembly_flow_area / a.assembly_wetted_perimeter;
}

Real
TriSubChannelMesh::getSubchannelFlowArea(unsigned int i_chan, Real z, unsigned int assembly) const
{
  const auto & a = _assemblies[assembly];
  Real standard_area = 0.0;
  Real rod_area = 0.0;
  Real wire_area = 0.0;

  const Real theta =
      std::acos(a.hwire / std::sqrt(std::pow(a.hwire, 2) +
                                    std::pow(libMesh::pi * (a.pin_diameter + a.dwire), 2)));
  const auto subch_type = getSubchannelType(i_chan, assembly);
  if (subch_type == EChannelType::CENTER)
  {
    standard_area = std::pow(a.pitch, 2) * std::sqrt(3.0) / 4.0;
    rod_area = libMesh::pi * std::pow(a.pin_diameter, 2) / 8.0;
    wire_area = libMesh::pi * std::pow(a.dwire, 2) / 8.0 / std::cos(theta);
  }
  else if (subch_type == EChannelType::EDGE)
  {
    standard_area = a.pitch * (a.pin_diameter / 2.0 + a.duct_to_pin_gap);
    rod_area = libMesh::pi * std::pow(a.pin_diameter, 2) / 8.0;
    wire_area = libMesh::pi * std::pow(a.dwire, 2) / 8.0 / std::cos(theta);
  }
  else
  {
    standard_area = 1.0 / std::sqrt(3.0) * std::pow(a.pin_diameter / 2.0 + a.duct_to_pin_gap, 2);
    rod_area = libMesh::pi * std::pow(a.pin_diameter, 2) / 24.0;
    wire_area = libMesh::pi * std::pow(a.dwire, 2) / 24.0 / std::cos(theta);
  }

  Real flow_area = standard_area - rod_area - wire_area;

  unsigned int blockage_index = 0;
  for (const auto & i_blockage : a.index_blockage)
  {
    if (i_chan == i_blockage && z >= a.z_blockage.front() && z <= a.z_blockage.back())
      flow_area *= a.reduction_blockage[blockage_index];
    blockage_index++;
  }

  return flow_area;
}

Real
TriSubChannelMesh::getSubchannelWettedPerimeter(unsigned int i_chan, unsigned int assembly) const
{
  const auto & a = _assemblies[assembly];
  const Real theta =
      std::acos(a.hwire / std::sqrt(std::pow(a.hwire, 2) +
                                    std::pow(libMesh::pi * (a.pin_diameter + a.dwire), 2)));
  const Real rod_circumference = libMesh::pi * a.pin_diameter;
  const Real wire_circumference = libMesh::pi * a.dwire;
  const auto subch_type = getSubchannelType(i_chan, assembly);

  if (subch_type == EChannelType::CENTER)
    return 0.5 * rod_circumference + 0.5 * wire_circumference / std::cos(theta);
  else if (subch_type == EChannelType::EDGE)
    return 0.5 * rod_circumference + 0.5 * wire_circumference / std::cos(theta) + a.pitch;
  else
    return (rod_circumference + wire_circumference / std::cos(theta)) / 6.0 +
           2.0 / std::sqrt(3.0) * (a.pin_diameter / 2.0 + a.duct_to_pin_gap);
}

unsigned int
TriSubChannelMesh::getPinIndexFromPoint(const Point & p, unsigned int assembly) const
{
  /// Function that returns the pin number given a point

  return this->pinIndex(p, assembly);
}

unsigned int
TriSubChannelMesh::pinIndex(const Point & p_global, unsigned int assembly) const
{
  const auto & a = _assemblies[assembly];
  // The lookup below is written for an assembly centered at the origin
  const Point p = p_global - a.center;
  /// Function that returns the pin number given a point

  // Define the current ring
  Real distance_rod;
  Real d0 = 1e5;
  unsigned int current_rod = 0;

  std::vector<Point> positions;
  Point center(0, 0);
  this->pinPositions(positions, a.n_rings, a.pitch, center);
  for (const auto i : make_range(a.npins))
  {
    Real x_dist = positions[i](0) - p(0);
    Real y_dist = positions[i](1) - p(1);
    distance_rod = std::sqrt(std::pow(x_dist, 2) + std::pow(y_dist, 2));
    if (distance_rod < d0)
    {
      d0 = distance_rod;
      current_rod = i;
    }
  }

  return current_rod;
}

void
TriSubChannelMesh::buildAssembly(TriAssemblyData & data)
{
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
  // the indicator used while setting data.gap_to_chan_map array
  std::vector<std::pair<unsigned int, unsigned int>> gap_fill;
  TriSubChannelMesh::pinPositions(data.pin_position, data.n_rings, data.pitch, Point(0, 0));
  data.npins = data.pin_position.size();
  // assign the pins to the corresponding rings
  unsigned int k = 0; // initialize the fuel Pin counter index
  data.pins_in_rings.resize(data.n_rings);
  data.pins_in_rings[0].push_back(k++);
  for (const auto i : make_range(1u, data.n_rings))
    for ([[maybe_unused]] const auto j : make_range(i * 6))
      data.pins_in_rings[i].push_back(k++);
  //  Given the number of pins and number of fuel Pin rings, the number of subchannels can be
  //  computed as follows:
  unsigned int chancount = 0.0;
  // Summing internal channels
  for (const auto j : make_range(data.n_rings - 1))
    chancount += j * 6;
  // Adding external channels to the total count
  data.n_channels = chancount + data.npins - 1 + (data.n_rings - 1) * 6 + 6;

  data.chan_to_pin_map.resize(data.n_channels);
  data.pin_to_chan_map.resize(data.npins);
  data.subch_type.resize(data.n_channels);
  data.n_gaps = data.n_channels + data.npins - 1; /// initial assignment
  data.gap_to_chan_map.resize(data.n_gaps);
  data.gap_to_pin_map.resize(data.n_gaps);
  gap_fill.resize(data.n_gaps);
  data.chan_to_gap_map.resize(data.n_channels);
  data.gap_pairs_sf.resize(data.n_channels);
  data.chan_pairs_sf.resize(data.n_channels);
  data.gij_map.resize(data.n_cells + 1);
  data.sign_id_crossflow_map.resize(data.n_channels);
  data.gap_type.resize(data.n_gaps);
  data.subchannel_position.resize(data.n_channels);

  for (const auto i : make_range(data.n_channels))
  {
    data.chan_to_pin_map[i].reserve(3);
    data.chan_to_gap_map[i].reserve(3);
    data.sign_id_crossflow_map[i].reserve(3);
    data.subchannel_position[i].reserve(3);
    for ([[maybe_unused]] const auto j : make_range(3u))
    {
      data.sign_id_crossflow_map.at(i).push_back(positive_flow);
      data.subchannel_position.at(i).push_back(0.0);
    }
  }

  for (const auto iz : make_range(data.n_cells + 1))
  {
    data.gij_map[iz].reserve(data.n_gaps);
  }

  for (const auto i : make_range(data.npins))
    data.pin_to_chan_map[i].reserve(6);

  // create the subchannels
  k = 0; // initialize the subchannel counter index
  kgap = 0;
  // for each ring we trace the subchannels by pairing up to neighbor pins and looking for the third
  // Pin at inner or outer ring compared to the current ring.
  for (const auto i : make_range(1u, data.n_rings))
  {
    // find the closest Pin at back ring
    for (const auto j : index_range(data.pins_in_rings[i]))
    {
      if (j == data.pins_in_rings[i].size() - 1)
      {
        data.chan_to_pin_map[k].push_back(data.pins_in_rings[i][j]);
        data.chan_to_pin_map[k].push_back(data.pins_in_rings[i][0]);
        avg_coor_x = 0.5 * (data.pin_position[data.pins_in_rings[i][j]](0) +
                            data.pin_position[data.pins_in_rings[i][0]](0));
        avg_coor_y = 0.5 * (data.pin_position[data.pins_in_rings[i][j]](1) +
                            data.pin_position[data.pins_in_rings[i][0]](1));
        data.gap_to_pin_map[kgap].first = data.pins_in_rings[i][0];
        data.gap_to_pin_map[kgap].second = data.pins_in_rings[i][j];
        data.gap_type[kgap] = EChannelType::CENTER;
        kgap = kgap + 1;
      }
      else
      {
        data.chan_to_pin_map[k].push_back(data.pins_in_rings[i][j]);
        data.chan_to_pin_map[k].push_back(data.pins_in_rings[i][j + 1]);
        avg_coor_x = 0.5 * (data.pin_position[data.pins_in_rings[i][j]](0) +
                            data.pin_position[data.pins_in_rings[i][j + 1]](0));
        avg_coor_y = 0.5 * (data.pin_position[data.pins_in_rings[i][j]](1) +
                            data.pin_position[data.pins_in_rings[i][j + 1]](1));
        data.gap_to_pin_map[kgap].first = data.pins_in_rings[i][j];
        data.gap_to_pin_map[kgap].second = data.pins_in_rings[i][j + 1];
        data.gap_type[kgap] = EChannelType::CENTER;
        kgap = kgap + 1;
      }

      dist0 = 1.0e+5;

      data.chan_to_pin_map[k].push_back(data.pins_in_rings[i - 1][0]);
      unsigned int l0 = 0;

      for (const auto l : index_range(data.pins_in_rings[i - 1]))
      {
        dist = std::sqrt(pow(data.pin_position[data.pins_in_rings[i - 1][l]](0) - avg_coor_x, 2) +
                         pow(data.pin_position[data.pins_in_rings[i - 1][l]](1) - avg_coor_y, 2));

        if (dist < dist0)
        {
          data.chan_to_pin_map[k][2] = data.pins_in_rings[i - 1][l];
          l0 = l;
          dist0 = dist;
        } // if
      } // l

      data.gap_to_pin_map[kgap].first = data.pins_in_rings[i][j];
      data.gap_to_pin_map[kgap].second = data.pins_in_rings[i - 1][l0];
      data.gap_type[kgap] = EChannelType::CENTER;
      kgap = kgap + 1;
      data.subch_type[k] = EChannelType::CENTER;
      k = k + 1;
    } // for j

    // find the closest Pin at front ring
    for (const auto j : index_range(data.pins_in_rings[i]))
    {
      if (j == data.pins_in_rings[i].size() - 1)
      {
        data.chan_to_pin_map[k].push_back(data.pins_in_rings[i][j]);
        data.chan_to_pin_map[k].push_back(data.pins_in_rings[i][0]);
        avg_coor_x = 0.5 * (data.pin_position[data.pins_in_rings[i][j]](0) +
                            data.pin_position[data.pins_in_rings[i][0]](0));
        avg_coor_y = 0.5 * (data.pin_position[data.pins_in_rings[i][j]](1) +
                            data.pin_position[data.pins_in_rings[i][0]](1));
      }
      else
      {
        data.chan_to_pin_map[k].push_back(data.pins_in_rings[i][j]);
        data.chan_to_pin_map[k].push_back(data.pins_in_rings[i][j + 1]);
        avg_coor_x = 0.5 * (data.pin_position[data.pins_in_rings[i][j]](0) +
                            data.pin_position[data.pins_in_rings[i][j + 1]](0));
        avg_coor_y = 0.5 * (data.pin_position[data.pins_in_rings[i][j]](1) +
                            data.pin_position[data.pins_in_rings[i][j + 1]](1));
      }

      // if the outermost ring, set the edge subchannels first... then the corner subchannels
      if (i == data.n_rings - 1)
      {
        // add  edges
        data.subch_type[k] = EChannelType::EDGE; // an edge subchannel is created
        data.gap_to_pin_map[kgap].first = data.pins_in_rings[i][j];
        data.gap_to_pin_map[kgap].second = data.pins_in_rings[i][j];
        data.gap_type[kgap] = EChannelType::EDGE;
        data.chan_to_gap_map[k].push_back(kgap);
        kgap = kgap + 1;
        k = k + 1;

        if (j % i == 0)
        {
          // generate a corner subchannel, generate the additional gap and fix chan_to_gap_map
          data.gap_to_pin_map[kgap].first = data.pins_in_rings[i][j];
          data.gap_to_pin_map[kgap].second = data.pins_in_rings[i][j];
          data.gap_type[kgap] = EChannelType::CORNER;

          // corner subchannel
          data.chan_to_pin_map[k].push_back(data.pins_in_rings[i][j]);
          data.chan_to_gap_map[k].push_back(kgap - 1);
          data.chan_to_gap_map[k].push_back(kgap);
          data.subch_type[k] = EChannelType::CORNER;

          kgap = kgap + 1;
          k = k + 1;
        }
        // if not the outer most ring
      }
      else
      {
        dist0 = 1.0e+5;
        unsigned int l0 = 0;
        data.chan_to_pin_map[k].push_back(data.pins_in_rings[i + 1][0]);
        for (const auto l : index_range(data.pins_in_rings[i + 1]))
        {
          dist = std::sqrt(pow(data.pin_position[data.pins_in_rings[i + 1][l]](0) - avg_coor_x, 2) +
                           pow(data.pin_position[data.pins_in_rings[i + 1][l]](1) - avg_coor_y, 2));
          if (dist < dist0)
          {
            data.chan_to_pin_map[k][2] = data.pins_in_rings[i + 1][l];
            dist0 = dist;
            l0 = l;
          } // if
        } // l

        data.gap_to_pin_map[kgap].first = data.pins_in_rings[i][j];
        data.gap_to_pin_map[kgap].second = data.pins_in_rings[i + 1][l0];
        data.gap_type[kgap] = EChannelType::CENTER;
        kgap = kgap + 1;
        data.subch_type[k] = EChannelType::CENTER;
        k = k + 1;
      } // if
    } // for j
  } // for i

  // Constructing pins to channels mao
  for (const auto loc_rod : make_range(data.npins))
  {
    for (const auto i : make_range(data.n_channels))
    {
      bool rod_in_sc = false;
      for (unsigned int j : data.chan_to_pin_map[i])
      {
        if (j == loc_rod)
          rod_in_sc = true;
      }
      if (rod_in_sc)
      {
        data.pin_to_chan_map[loc_rod].push_back(i);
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
   * entries, matching data.sign_id_crossflow_map and the reverse data.gap_to_chan_map
   * construction below, so the second corner lookup is skipped once those three entries are already
   * present.
   */
  for (const auto i : make_range(data.n_channels))
  {
    if (data.subch_type[i] == EChannelType::CENTER)
    {
      for (const auto j : make_range(data.n_gaps))
      {
        if (data.gap_type[j] == EChannelType::CENTER)
        {
          if (((data.chan_to_pin_map[i][0] == data.gap_to_pin_map[j].first) &&
               (data.chan_to_pin_map[i][1] == data.gap_to_pin_map[j].second)) ||
              ((data.chan_to_pin_map[i][0] == data.gap_to_pin_map[j].second) &&
               (data.chan_to_pin_map[i][1] == data.gap_to_pin_map[j].first)))
          {
            data.chan_to_gap_map[i].push_back(j);
          }

          if (((data.chan_to_pin_map[i][0] == data.gap_to_pin_map[j].first) &&
               (data.chan_to_pin_map[i][2] == data.gap_to_pin_map[j].second)) ||
              ((data.chan_to_pin_map[i][0] == data.gap_to_pin_map[j].second) &&
               (data.chan_to_pin_map[i][2] == data.gap_to_pin_map[j].first)))
          {
            data.chan_to_gap_map[i].push_back(j);
          }

          if (((data.chan_to_pin_map[i][1] == data.gap_to_pin_map[j].first) &&
               (data.chan_to_pin_map[i][2] == data.gap_to_pin_map[j].second)) ||
              ((data.chan_to_pin_map[i][1] == data.gap_to_pin_map[j].second) &&
               (data.chan_to_pin_map[i][2] == data.gap_to_pin_map[j].first)))
          {
            data.chan_to_gap_map[i].push_back(j);
          }
        }
      } // for j
    }
    else if (data.subch_type[i] == EChannelType::EDGE)
    {
      for (const auto j : make_range(data.n_gaps))
      {
        if (data.gap_type[j] == EChannelType::CENTER)
        {
          if (((data.chan_to_pin_map[i][0] == data.gap_to_pin_map[j].first) &&
               (data.chan_to_pin_map[i][1] == data.gap_to_pin_map[j].second)) ||
              ((data.chan_to_pin_map[i][0] == data.gap_to_pin_map[j].second) &&
               (data.chan_to_pin_map[i][1] == data.gap_to_pin_map[j].first)))
          {
            data.chan_to_gap_map[i].push_back(j);
          }
        }
      }

      icorner = 0;
      for (const auto k : make_range(data.n_channels))
      {
        if (data.subch_type[k] == EChannelType::CORNER &&
            data.chan_to_pin_map[i][1] == data.chan_to_pin_map[k][0])
        {
          data.chan_to_gap_map[i].push_back(data.chan_to_gap_map[k][1]);
          icorner = 1;
          break;
        } // if
      } // for

      // Check whether the edge channel's first pin is also a corner pin. This second corner lookup
      // is only needed while the edge channel still needs another perimeter gap.
      if (data.chan_to_gap_map[i].size() < 3)
      {
        for (const auto k : make_range(data.n_channels))
        {
          if (data.subch_type[k] == EChannelType::CORNER &&
              data.chan_to_pin_map[i][0] == data.chan_to_pin_map[k][0])
          {
            data.chan_to_gap_map[i].push_back(data.chan_to_gap_map[k][1] + 1);
            icorner = 1;
            break;
          }
        }
      }

      if (icorner == 0)
      {
        data.chan_to_gap_map[i].push_back(data.chan_to_gap_map[i][0] + 1);
      }
    }
  }

  // find gap_to_chan_map pair
  for (const auto j : make_range(data.n_gaps))
  {
    for (const auto i : make_range(data.n_channels))
    {
      if (data.subch_type[i] == EChannelType::CENTER || data.subch_type[i] == EChannelType::EDGE)
      {
        if ((j == data.chan_to_gap_map[i][0]) || (j == data.chan_to_gap_map[i][1]) ||
            (j == data.chan_to_gap_map[i][2]))
        {
          if (data.gap_to_chan_map[j].first == 0 && gap_fill[j].first == 0)
          {
            data.gap_to_chan_map[j].first = i;
            gap_fill[j].first = 1;
          }
          else if (data.gap_to_chan_map[j].second == 0 && gap_fill[j].second == 0)
          {
            data.gap_to_chan_map[j].second = i;
            gap_fill[j].second = 1;
          }
          else
          {
          }
        }
      }
      else if (data.subch_type[i] == EChannelType::CORNER)
      {
        if ((j == data.chan_to_gap_map[i][0]) || (j == data.chan_to_gap_map[i][1]))
        {
          if (data.gap_to_chan_map[j].first == 0 && gap_fill[j].first == 0)
          {
            data.gap_to_chan_map[j].first = i;
            gap_fill[j].first = 1;
          }
          else if (data.gap_to_chan_map[j].second == 0 && gap_fill[j].second == 0)
          {
            data.gap_to_chan_map[j].second = i;
            gap_fill[j].second = 1;
          }
          else
          {
          }
        }
      }
    } // i
  } // j

  for (const auto k : make_range(data.n_channels))
  {
    if (data.subch_type[k] == EChannelType::EDGE)
    {
      data.gap_pairs_sf[k].first = data.chan_to_gap_map[k][0];
      data.gap_pairs_sf[k].second = data.chan_to_gap_map[k][2];
      auto k1 = data.gap_pairs_sf[k].first;
      auto k2 = data.gap_pairs_sf[k].second;
      if (data.gap_to_chan_map[k1].first == k)
      {
        data.chan_pairs_sf[k].first = data.gap_to_chan_map[k1].second;
      }
      else
      {
        data.chan_pairs_sf[k].first = data.gap_to_chan_map[k1].first;
      }

      if (data.gap_to_chan_map[k2].first == k)
      {
        data.chan_pairs_sf[k].second = data.gap_to_chan_map[k2].second;
      }
      else
      {
        data.chan_pairs_sf[k].second = data.gap_to_chan_map[k2].first;
      }
    }
    else if (data.subch_type[k] == EChannelType::CORNER)
    {
      data.gap_pairs_sf[k].first = data.chan_to_gap_map[k][1];
      data.gap_pairs_sf[k].second = data.chan_to_gap_map[k][0];

      auto k1 = data.gap_pairs_sf[k].first;
      auto k2 = data.gap_pairs_sf[k].second;

      if (data.gap_to_chan_map[k1].first == k)
      {
        data.chan_pairs_sf[k].first = data.gap_to_chan_map[k1].second;
      }
      else
      {
        data.chan_pairs_sf[k].first = data.gap_to_chan_map[k1].first;
      }

      if (data.gap_to_chan_map[k2].first == k)
      {
        data.chan_pairs_sf[k].second = data.gap_to_chan_map[k2].second;
      }
      else
      {
        data.chan_pairs_sf[k].second = data.gap_to_chan_map[k2].first;
      }
    }
  }

  // set the data.gij_map
  for (const auto iz : make_range(data.n_cells + 1))
  {
    for (const auto i_gap : make_range(data.n_gaps))
    {
      if (data.gap_type[i_gap] == EChannelType::CENTER)
      {
        data.gij_map[iz].push_back(data.pitch - data.pin_diameter);
      }
      else if (data.gap_type[i_gap] == EChannelType::EDGE ||
               data.gap_type[i_gap] == EChannelType::CORNER)
      {
        data.gij_map[iz].push_back(data.duct_to_pin_gap);
      }
    }
  }

  for (const auto i : make_range(data.n_channels))
  {
    if (data.subch_type[i] == EChannelType::CENTER || data.subch_type[i] == EChannelType::EDGE)
    {
      for (const auto k : make_range(3u))
      {
        for (const auto j : make_range(data.n_gaps))
        {
          if (data.chan_to_gap_map[i][k] == j && i == data.gap_to_chan_map[j].first)
          {
            if (i > data.gap_to_chan_map[j].second)
            {
              data.sign_id_crossflow_map[i][k] = negative_flow;
            }
            else
            {
              data.sign_id_crossflow_map[i][k] = positive_flow;
            }
          }
          else if (data.chan_to_gap_map[i][k] == j && i == data.gap_to_chan_map[j].second)
          {
            if (i > data.gap_to_chan_map[j].first)
            {
              data.sign_id_crossflow_map[i][k] = negative_flow;
            }
            else
            {
              data.sign_id_crossflow_map[i][k] = positive_flow;
            }
          }
        } // j
      } // k
    }
    else if (data.subch_type[i] == EChannelType::CORNER)
    {
      for (const auto k : make_range(2u))
      {
        for (const auto j : make_range(data.n_gaps))
        {
          if (data.chan_to_gap_map[i][k] == j && i == data.gap_to_chan_map[j].first)
          {
            if (i > data.gap_to_chan_map[j].second)
            {
              data.sign_id_crossflow_map[i][k] = negative_flow;
            }
            else
            {
              data.sign_id_crossflow_map[i][k] = positive_flow;
            }
          }
          else if (data.chan_to_gap_map[i][k] == j && i == data.gap_to_chan_map[j].second)
          {
            if (i > data.gap_to_chan_map[j].first)
            {
              data.sign_id_crossflow_map[i][k] = negative_flow;
            }
            else
            {
              data.sign_id_crossflow_map[i][k] = positive_flow;
            }
          }
        } // j
      } // k
    } // subch_type =2
  } // i

  // set the subchannel positions
  for (const auto i : make_range(data.n_channels))
  {
    if (data.subch_type[i] == EChannelType::CENTER)
    {
      data.subchannel_position[i][0] = (data.pin_position[data.chan_to_pin_map[i][0]](0) +
                                        data.pin_position[data.chan_to_pin_map[i][1]](0) +
                                        data.pin_position[data.chan_to_pin_map[i][2]](0)) /
                                       3.0;
      data.subchannel_position[i][1] = (data.pin_position[data.chan_to_pin_map[i][0]](1) +
                                        data.pin_position[data.chan_to_pin_map[i][1]](1) +
                                        data.pin_position[data.chan_to_pin_map[i][2]](1)) /
                                       3.0;
    }
    else if (data.subch_type[i] == EChannelType::EDGE)
    {
      for (const auto j : make_range(data.n_channels))
      {
        if (data.subch_type[j] == EChannelType::CENTER &&
            ((data.chan_to_pin_map[i][0] == data.chan_to_pin_map[j][0] &&
              data.chan_to_pin_map[i][1] == data.chan_to_pin_map[j][1]) ||
             (data.chan_to_pin_map[i][0] == data.chan_to_pin_map[j][1] &&
              data.chan_to_pin_map[i][1] == data.chan_to_pin_map[j][0])))
        {
          x0 = data.pin_position[data.chan_to_pin_map[j][2]](0);
          y0 = data.pin_position[data.chan_to_pin_map[j][2]](1);
        }
        else if (data.subch_type[j] == EChannelType::CENTER &&
                 ((data.chan_to_pin_map[i][0] == data.chan_to_pin_map[j][0] &&
                   data.chan_to_pin_map[i][1] == data.chan_to_pin_map[j][2]) ||
                  (data.chan_to_pin_map[i][0] == data.chan_to_pin_map[j][2] &&
                   data.chan_to_pin_map[i][1] == data.chan_to_pin_map[j][0])))
        {
          x0 = data.pin_position[data.chan_to_pin_map[j][1]](0);
          y0 = data.pin_position[data.chan_to_pin_map[j][1]](1);
        }
        else if (data.subch_type[j] == EChannelType::CENTER &&
                 ((data.chan_to_pin_map[i][0] == data.chan_to_pin_map[j][1] &&
                   data.chan_to_pin_map[i][1] == data.chan_to_pin_map[j][2]) ||
                  (data.chan_to_pin_map[i][0] == data.chan_to_pin_map[j][2] &&
                   data.chan_to_pin_map[i][1] == data.chan_to_pin_map[j][1])))
        {
          x0 = data.pin_position[data.chan_to_pin_map[j][0]](0);
          y0 = data.pin_position[data.chan_to_pin_map[j][0]](1);
        }
        x1 = 0.5 * (data.pin_position[data.chan_to_pin_map[i][0]](0) +
                    data.pin_position[data.chan_to_pin_map[i][1]](0));
        y1 = 0.5 * (data.pin_position[data.chan_to_pin_map[i][0]](1) +
                    data.pin_position[data.chan_to_pin_map[i][1]](1));
        a1 = data.pin_diameter / 2.0 + data.duct_to_pin_gap / 2.0;
        a2 = std::sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0)) + a1;
        data.subchannel_position[i][0] = (a2 * x1 - a1 * x0) / (a2 - a1);
        data.subchannel_position[i][1] = (a2 * y1 - a1 * y0) / (a2 - a1);
      } // j
    }
    else if (data.subch_type[i] == EChannelType::CORNER)
    {
      x0 = data.pin_position[0](0);
      y0 = data.pin_position[0](1);
      x1 = data.pin_position[data.chan_to_pin_map[i][0]](0);
      y1 = data.pin_position[data.chan_to_pin_map[i][0]](1);
      a1 = data.pin_diameter / 2.0 + data.duct_to_pin_gap / 2.0;
      a2 = std::sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0)) + a1;
      data.subchannel_position[i][0] = (a2 * x1 - a1 * x0) / (a2 - a1);
      data.subchannel_position[i][1] = (a2 * y1 - a1 * y0) / (a2 - a1);
    }
  }

  // Reduce reserved memory in the channel-to-gap map.
  for (auto & gap : data.chan_to_gap_map)
  {
    gap.shrink_to_fit();
  }
}

void
TriSubChannelMesh::pinPositions(std::vector<Point> & positions,
                                unsigned int nrings,
                                Real pitch,
                                Point center)
{
  /// Defining parameters
  // distance: it is the distance to the next Pin
  //
  Real theta = 0.0;
  Real dtheta = 0.0;
  Real distance = 0.0;
  Real theta1 = 0.0;
  Real theta_corrected = 0.0;
  Real pi = libMesh::pi;
  unsigned int k = 0;
  positions.emplace_back(center(0), center(1));
  for (const auto i : make_range(1u, nrings))
  {
    dtheta = 2.0 * pi / (i * 6);
    theta = 0.0;
    for ([[maybe_unused]] const auto j : make_range(i * 6))
    {
      k = k + 1;
      theta1 = fmod(theta + 1.0e-10, pi / 3.0);
      distance = std::sqrt((pow(i * pitch, 2) + pow(theta1 / dtheta * pitch, 2) -
                            2.0 * i * pitch * (theta1 / dtheta * pitch) * std::cos(pi / 3.0)));
      double argument = 1.0 / (i * pitch) / distance / 2.0 *
                        (std::pow(i * pitch, 2.0) + std::pow(distance, 2.0) -
                         std::pow(theta1 / dtheta * pitch, 2.0));
      // Check if the argument to std::acos() is within the valid range [-1, 1]
      if (argument >= -1.0 && argument <= 1.0)
      {
        theta_corrected = std::acos(argument);
      }
      else if (argument > 1.0)
      {
        theta_corrected = 0.0;
      }
      else
      {
        theta_corrected = pi;
      }
      if (theta1 < 1.0e-6)
      {
        theta_corrected = theta;
      }
      else
      {
        if (theta > pi / 3.0 && theta <= 2.0 / 3.0 * pi)
          theta_corrected = theta_corrected + pi / 3.0;
        else if (theta > 2.0 / 3.0 * pi && theta <= pi)
          theta_corrected = theta_corrected + 2.0 / 3.0 * pi;
        else if (theta > pi && theta <= 4.0 / 3.0 * pi)
          theta_corrected = theta_corrected + pi;
        else if (theta > 4.0 / 3.0 * pi && theta <= 5.0 / 3.0 * pi)
          theta_corrected = theta_corrected + 4.0 / 3.0 * pi;
        else if (theta > 5.0 / 3.0 * pi && theta <= 2.0 * pi)
          theta_corrected = theta_corrected + 5.0 / 3.0 * pi;
      }
      positions.emplace_back(center(0) + distance * std::cos(theta_corrected),
                             center(1) + distance * std::sin(theta_corrected));
      theta = theta + dtheta;
    } // j
  } // i
}
