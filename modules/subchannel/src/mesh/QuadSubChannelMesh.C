//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "QuadSubChannelMesh.h"
#include <cmath>
#include <limits>
#include "libmesh/edge_edge2.h"
#include "libmesh/unstructured_mesh.h"

registerMooseObject("SubChannelApp", QuadSubChannelMesh);

InputParameters
QuadSubChannelMesh::validParams()
{
  InputParameters params = SubChannelMesh::validParams();
  params.addClassDescription("Creates an subchannel mesh container for a square "
                             "lattice arrangement");
  return params;
}

QuadSubChannelMesh::QuadSubChannelMesh(const InputParameters & params)
  : SubChannelMesh(params), _assemblies(1)
{
}

QuadSubChannelMesh::QuadSubChannelMesh(const QuadSubChannelMesh & other_mesh)
  : SubChannelMesh(other_mesh), _assemblies(other_mesh._assemblies)
{
  if (_assemblies[0].nx < 2 && _assemblies[0].ny < 2)
    mooseError(name(),
               ": The number of subchannels cannot be less than 2 in both directions (x and y). "
               "Smallest assembly allowed is either 2X1 or 1X2. ");
}

Node *
QuadSubChannelMesh::getChannelNode(unsigned int i_chan,
                                   unsigned int iz,
                                   unsigned int assembly) const
{
  return _assemblies[assembly].nodes[i_chan][iz];
}

Node *
QuadSubChannelMesh::getPinNode(unsigned int i_pin, unsigned int iz, unsigned int assembly) const
{
  return _assemblies[assembly].pin_nodes[i_pin][iz];
}

std::unique_ptr<MooseMesh>
QuadSubChannelMesh::safeClone() const
{
  return _app.getFactory().copyConstruct(*this);
}

void
QuadSubChannelMesh::buildMesh()
{
}

void
QuadSubChannelMesh::computeAssemblyHydraulicParameters(unsigned int assembly)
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
QuadSubChannelMesh::getSubchannelFlowArea(unsigned int i_chan, Real z, unsigned int assembly) const
{
  const auto & a = _assemblies[assembly];
  Real standard_area = 0.0;
  Real rod_area = 0.0;
  Real additional_area = 0.0;

  const auto subch_type = getSubchannelType(i_chan, assembly);
  if (subch_type == EChannelType::CORNER)
  {
    standard_area = 0.25 * a.pitch * a.pitch;
    rod_area = 0.25 * 0.25 * libMesh::pi * a.pin_diameter * a.pin_diameter;
    additional_area = a.pitch * a.side_gap + a.side_gap * a.side_gap;
  }
  else if (subch_type == EChannelType::EDGE)
  {
    standard_area = 0.5 * a.pitch * a.pitch;
    rod_area = 0.5 * 0.25 * libMesh::pi * a.pin_diameter * a.pin_diameter;
    additional_area = a.pitch * a.side_gap;
  }
  else
  {
    standard_area = a.pitch * a.pitch;
    rod_area = 0.25 * libMesh::pi * a.pin_diameter * a.pin_diameter;
  }

  Real flow_area = standard_area + additional_area - rod_area;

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
QuadSubChannelMesh::getSubchannelWettedPerimeter(unsigned int i_chan, unsigned int assembly) const
{
  const auto & a = _assemblies[assembly];
  const Real rod_circumference = libMesh::pi * a.pin_diameter;
  const auto subch_type = getSubchannelType(i_chan, assembly);

  if (subch_type == EChannelType::CORNER)
    return 0.25 * rod_circumference + a.pitch + 2.0 * a.side_gap;
  else if (subch_type == EChannelType::EDGE)
    return 0.5 * rod_circumference + a.pitch;
  else
    return rod_circumference;
}

unsigned int
QuadSubChannelMesh::getSubchannelIndexFromPoint(const Point & p_global, unsigned int assembly) const
{
  const auto & a = _assemblies[assembly];
  // The lookup below is written for an assembly centered at the origin
  const Point p = p_global - a.center;
  Real offset_x = (a.nx - 1) * a.pitch / 2.0;
  Real offset_y = (a.ny - 1) * a.pitch / 2.0;
  unsigned int i = (p(0) + offset_x + 0.5 * a.pitch) / a.pitch;
  unsigned int j = (p(1) + offset_y + 0.5 * a.pitch) / a.pitch;
  return j * a.nx + i;
}

unsigned int
QuadSubChannelMesh::channelIndex(const Point & pt_global, unsigned int assembly) const
{
  const auto & a = _assemblies[assembly];
  // The lookup below is written for an assembly centered at the origin
  const Point pt = pt_global - a.center;
  // this is identical to getSubchannelIndexFromPoint, but when it is given a point "outside" the
  // normal subchannel geometry (i.e. a point that lies in a gap around the lattice) we still report
  // a valid subchannel index this is needed for transferring the solution onto a visualization mesh

  Real offset_x = (a.nx - 1) * a.pitch / 2.0;
  Real offset_y = (a.ny - 1) * a.pitch / 2.0;
  int i = (pt(0) + offset_x + 0.5 * a.pitch) / a.pitch;
  int j = (pt(1) + offset_y + 0.5 * a.pitch) / a.pitch;

  i = std::max(0, i);
  i = std::min(i, (int)(a.nx - 1));

  j = std::max(0, j);
  j = std::min(j, (int)(a.ny - 1));

  return j * a.nx + i;
}

unsigned int
QuadSubChannelMesh::getPinIndexFromPoint(const Point & p_global, unsigned int assembly) const
{
  const auto & a = _assemblies[assembly];
  // The lookup below is written for an assembly centered at the origin
  const Point p = p_global - a.center;
  if (a.n_pins == 0)
    mooseError(name(), ": Cannot compute a pin index because this mesh has no pins.");

  Real offset_x = (a.nx - 2) * a.pitch / 2.0;
  Real offset_y = (a.ny - 2) * a.pitch / 2.0;
  unsigned int i = (p(0) + offset_x) / a.pitch;
  unsigned int j = (p(1) + offset_y) / a.pitch;
  return j * (a.nx - 1) + i;
}

unsigned int
QuadSubChannelMesh::pinIndex(const Point & p_global, unsigned int assembly) const
{
  const auto & a = _assemblies[assembly];
  // The lookup below is written for an assembly centered at the origin
  const Point p = p_global - a.center;
  if (a.n_pins == 0)
    mooseError(name(), ": Cannot compute a pin index because this mesh has no pins.");

  Real offset_x = (a.nx - 2) * a.pitch / 2.0;
  Real offset_y = (a.ny - 2) * a.pitch / 2.0;
  unsigned int i = (p(0) + offset_x) / a.pitch;
  unsigned int j = (p(1) + offset_y) / a.pitch;
  return j * (a.nx - 1) + i;
}

void
QuadSubChannelMesh::buildAssembly(QuadAssemblyData & data, const std::vector<Real> & k_blockage)
{
  // Defining the total length from 3 axial sections
  const Real L = data.unheated_length_entry + data.heated_length + data.unheated_length_exit;

  // Defining the position of the spacer grid in the numerical solution array
  std::vector<int> spacer_cell;
  for (const auto & elem : data.spacer_z)
    spacer_cell.emplace_back(std::round(elem * data.n_cells / L));

  // Defining the arrays for axial resistances
  std::vector<Real> kgrid(data.n_cells + 1, 0.0);
  data.k_grid.resize(data.n_channels, std::vector<Real>(data.n_cells + 1));

  // Summing the spacer resistance to the 1D grid resistance array
  for (const auto index : index_range(spacer_cell))
    kgrid[spacer_cell[index]] += data.spacer_k[index];

  // Creating the 2D grid resistance array
  for (const auto i : make_range(data.n_channels))
    data.k_grid[i] = kgrid;

  // Add blockage resistance to the 2D grid resistance array
  const Real dz = L / data.n_cells;
  for (const auto i : make_range(data.n_cells + 1))
    if ((dz * i >= data.z_blockage.front() && dz * i <= data.z_blockage.back()))
    {
      unsigned int index = 0;
      for (const auto & i_ch : data.index_blockage)
      {
        data.k_grid[i_ch][i] += k_blockage[index];
        index++;
      }
    }

  // Defining the size of the maps
  data.gap_to_chan_map.resize(data.n_gaps);
  data.gap_to_pin_map.resize(data.n_gaps);
  data.gapnodes.resize(data.n_gaps);
  data.chan_to_gap_map.resize(data.n_channels);
  data.chan_to_pin_map.resize(data.n_channels);
  data.pin_to_chan_map.resize(data.n_pins);
  data.sign_id_crossflow_map.resize(data.n_channels);
  data.gij_map.resize(data.n_cells + 1);
  data.subchannel_position.resize(data.n_channels);

  for (const auto i : make_range(data.n_channels))
  {
    data.subchannel_position[i].reserve(3);
    for ([[maybe_unused]] const auto j : make_range(3u))
      data.subchannel_position.at(i).push_back(0.0);
  }

  for (const auto iz : make_range(data.n_cells + 1))
    data.gij_map[iz].reserve(data.n_gaps);

  // Defining the signs for positive and negative flows
  const Real positive_flow = 1.0;
  const Real negative_flow = -1.0;

  // Defining the subchannel types
  data.subch_type.resize(data.n_channels);
  for (const auto iy : make_range(data.ny))
    for (const auto ix : make_range(data.nx))
    {
      const unsigned int i_ch = data.nx * iy + ix;
      const bool is_corner = (ix == 0 && iy == 0) || (ix == data.nx - 1 && iy == 0) ||
                             (ix == 0 && iy == data.ny - 1) ||
                             (ix == data.nx - 1 && iy == data.ny - 1);
      const bool is_edge = (ix == 0 || iy == 0 || ix == data.nx - 1 || iy == data.ny - 1);

      // Two channels side by side (a 1x2/2x1 grid) only occurs in verification cases; treat both
      // as CENTER. The smallest physical assembly is 2x2 subchannels around a single pin.
      if (data.n_channels == 2)
        data.subch_type[i_ch] = EChannelType::CENTER;
      else if (data.n_channels == 4)
        data.subch_type[i_ch] = EChannelType::CORNER;
      else if (is_corner)
        data.subch_type[i_ch] = EChannelType::CORNER;
      else if (is_edge)
        data.subch_type[i_ch] = EChannelType::EDGE;
      else
        data.subch_type[i_ch] = EChannelType::CENTER;
    }

  /**
   * Build channel-gap connectivity directly from the rectilinear channel grid.
   *
   * Each gap separates exactly two neighboring channels. The east-west pass connects channels that
   * are adjacent in the x direction, and the north-south pass connects channels that are adjacent
   * in the y direction.
   * As each gap is created, both the reverse map (data.gap_to_chan_map) and the forward channel
   * maps
   * (data.chan_to_gap_map) are filled, and opposite crossflow signs are assigned to the two
   * channels.
   *
   * Boundary gaps use a half pin-to-pin spacing plus the duct side gap, while interior gaps use the
   * full pin-to-pin gap width.
   */
  unsigned int i_gap = 0;
  for (const auto iy : make_range(data.ny))
    for (const auto ix : make_range(data.nx - 1))
    {
      const unsigned int i_ch = data.nx * iy + ix;
      const unsigned int j_ch = data.nx * iy + (ix + 1);
      data.gap_to_chan_map[i_gap] = {i_ch, j_ch};
      data.chan_to_gap_map[i_ch].push_back(i_gap);
      data.chan_to_gap_map[j_ch].push_back(i_gap);
      data.sign_id_crossflow_map[i_ch].push_back(positive_flow);
      data.sign_id_crossflow_map[j_ch].push_back(negative_flow);

      // Make a gap size map.
      if (iy == 0 || iy == data.ny - 1)
        data.gij_map[0].push_back((data.pitch - data.pin_diameter) / 2.0 + data.side_gap);
      else
        data.gij_map[0].push_back(data.pitch - data.pin_diameter);

      ++i_gap;
    }

  // Index the north-south gaps.
  for (const auto iy : make_range(data.ny - 1))
    for (const auto ix : make_range(data.nx))
    {
      const unsigned int i_ch = data.nx * iy + ix;
      const unsigned int j_ch = data.nx * (iy + 1) + ix;
      data.gap_to_chan_map[i_gap] = {i_ch, j_ch};
      data.chan_to_gap_map[i_ch].push_back(i_gap);
      data.chan_to_gap_map[j_ch].push_back(i_gap);
      data.sign_id_crossflow_map[i_ch].push_back(positive_flow);
      data.sign_id_crossflow_map[j_ch].push_back(negative_flow);

      // Make a gap size map.
      if (ix == 0 || ix == data.nx - 1)
        data.gij_map[0].push_back((data.pitch - data.pin_diameter) / 2.0 + data.side_gap);
      else
        data.gij_map[0].push_back(data.pitch - data.pin_diameter);

      ++i_gap;
    }

  for (const auto iz : make_range(1u, data.n_cells + 1))
    data.gij_map[iz] = data.gij_map[0];

  // Make pin to channel map.
  for (const auto iy : make_range(data.ny - 1))
    for (const auto ix : make_range(data.nx - 1))
    {
      const unsigned int i_pin = (data.nx - 1) * iy + ix;
      const unsigned int i_chan_1 = data.nx * iy + ix;
      const unsigned int i_chan_2 = data.nx * (iy + 1) + ix;
      const unsigned int i_chan_3 = data.nx * (iy + 1) + (ix + 1);
      const unsigned int i_chan_4 = data.nx * iy + (ix + 1);

      data.pin_to_chan_map[i_pin].push_back(i_chan_1);
      data.pin_to_chan_map[i_pin].push_back(i_chan_2);
      data.pin_to_chan_map[i_pin].push_back(i_chan_3);
      data.pin_to_chan_map[i_pin].push_back(i_chan_4);
    }

  // Set the subchannel positions so that the center of the assembly is the zero point.
  for (const auto iy : make_range(data.ny))
    for (const auto ix : make_range(data.nx))
    {
      const unsigned int i_ch = data.nx * iy + ix;
      const Real offset_x = (data.nx - 1) * data.pitch / 2.0;
      const Real offset_y = (data.ny - 1) * data.pitch / 2.0;
      data.subchannel_position[i_ch][0] = data.pitch * ix - offset_x;
      data.subchannel_position[i_ch][1] = data.pitch * iy - offset_y;
    }

  if (data.n_pins > 0)
  {
    // Make channel to pin map.
    for (const auto iy : make_range(data.ny)) // row
      for (const auto ix : make_range(data.nx))
      {
        const unsigned int i_ch = data.nx * iy + ix;

        // Corners contact 1/4 of one pin.
        if (iy == 0 && ix == 0)
          data.chan_to_pin_map[i_ch].push_back((data.nx - 1) * iy + ix);
        else if (iy == data.ny - 1 && ix == 0)
          data.chan_to_pin_map[i_ch].push_back((data.nx - 1) * (iy - 1) + ix);
        else if (iy == 0 && ix == data.nx - 1)
          data.chan_to_pin_map[i_ch].push_back((data.nx - 1) * iy + ix - 1);
        else if (iy == data.ny - 1 && ix == data.nx - 1)
          data.chan_to_pin_map[i_ch].push_back((data.nx - 1) * (iy - 1) + ix - 1);
        // Sides contact 1/4 of two pins.
        else if (iy == 0)
        {
          data.chan_to_pin_map[i_ch].push_back((data.nx - 1) * iy + ix);
          data.chan_to_pin_map[i_ch].push_back((data.nx - 1) * iy + ix - 1);
        }
        else if (iy == data.ny - 1)
        {
          data.chan_to_pin_map[i_ch].push_back((data.nx - 1) * (iy - 1) + ix);
          data.chan_to_pin_map[i_ch].push_back((data.nx - 1) * (iy - 1) + ix - 1);
        }
        else if (ix == 0)
        {
          data.chan_to_pin_map[i_ch].push_back((data.nx - 1) * iy + ix);
          data.chan_to_pin_map[i_ch].push_back((data.nx - 1) * (iy - 1) + ix);
        }
        else if (ix == data.nx - 1)
        {
          data.chan_to_pin_map[i_ch].push_back((data.nx - 1) * iy + ix - 1);
          data.chan_to_pin_map[i_ch].push_back((data.nx - 1) * (iy - 1) + ix - 1);
        }
        // Interior channels contact 1/4 of four pins.
        else
        {
          data.chan_to_pin_map[i_ch].push_back((data.nx - 1) * iy + ix);
          data.chan_to_pin_map[i_ch].push_back((data.nx - 1) * iy + ix - 1);
          data.chan_to_pin_map[i_ch].push_back((data.nx - 1) * (iy - 1) + ix);
          data.chan_to_pin_map[i_ch].push_back((data.nx - 1) * (iy - 1) + ix - 1);
        }
      }

    // Make gap to pin map.
    for (const auto ig : make_range(data.n_gaps))
    {
      const auto i_ch = data.gap_to_chan_map[ig].first;
      const auto j_ch = data.gap_to_chan_map[ig].second;
      const auto & i_pins = data.chan_to_pin_map[i_ch];
      const auto & j_pins = data.chan_to_pin_map[j_ch];

      // Initialize with default values.
      data.gap_to_pin_map[ig] = {10000, 10000};

      for (unsigned int i : i_pins)
        for (unsigned int j : j_pins)
          if (i == j)
          {
            if (data.gap_to_pin_map[ig].first == 10000)
            {
              data.gap_to_pin_map[ig].first = i;
              data.gap_to_pin_map[ig].second = i;
            }
            else
              data.gap_to_pin_map[ig].second = i;
          }
    }
  }

  // Reduce reserved memory in the channel-to-gap map.
  for (auto & gap : data.chan_to_gap_map)
    gap.shrink_to_fit();

  // Reduce reserved memory in the channel-to-pin map.
  for (auto & pin : data.chan_to_pin_map)
    pin.shrink_to_fit();

  // Reduce reserved memory in the pin-to-channel map.
  for (auto & pin : data.pin_to_chan_map)
    pin.shrink_to_fit();
}

void
QuadSubChannelMesh::generatePinCenters(
    unsigned int nx, unsigned int ny, Real pitch, Real elev, std::vector<Point> & pin_centers)
{
  mooseAssert(nx >= 2, "Number of channels in x-direction must be 2 or more.");
  mooseAssert(ny >= 2, "Number of channels in y-direction must be 2 or more.");

  Real offset_x = (nx - 2) * pitch / 2.0;
  Real offset_y = (ny - 2) * pitch / 2.0;
  for (const auto iy : make_range(ny - 1))
    for (const auto ix : make_range(nx - 1))
      pin_centers.push_back(Point(pitch * ix - offset_x, pitch * iy - offset_y, elev));
}
