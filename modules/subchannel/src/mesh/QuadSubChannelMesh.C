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
QuadSubChannelMesh::computeAssemblyHydraulicParameters()
{
  _assemblies[0].assembly_flow_area = 0.0;
  _assemblies[0].assembly_wetted_perimeter = 0.0;
  _assemblies[0].assembly_hydraulic_diameter = 0.0;

  const Real z = _assemblies[0].z_grid.empty() ? 0.0 : _assemblies[0].z_grid.front();

  for (const auto i_ch : make_range(_assemblies[0].n_channels))
  {
    _assemblies[0].assembly_flow_area += getSubchannelFlowArea(i_ch, z);
    _assemblies[0].assembly_wetted_perimeter += getSubchannelWettedPerimeter(i_ch);
  }

  if (_assemblies[0].assembly_wetted_perimeter == 0.0)
    mooseError(name(), ": Assembly wetted perimeter is zero; cannot compute hydraulic diameter.");

  _assemblies[0].assembly_hydraulic_diameter =
      4.0 * _assemblies[0].assembly_flow_area / _assemblies[0].assembly_wetted_perimeter;
}

Real
QuadSubChannelMesh::getSubchannelFlowArea(unsigned int i_chan, Real z) const
{
  Real standard_area = 0.0;
  Real rod_area = 0.0;
  Real additional_area = 0.0;

  const auto subch_type = getSubchannelType(i_chan);
  if (subch_type == EChannelType::CORNER)
  {
    standard_area = 0.25 * _assemblies[0].pitch * _assemblies[0].pitch;
    rod_area =
        0.25 * 0.25 * libMesh::pi * _assemblies[0].pin_diameter * _assemblies[0].pin_diameter;
    additional_area = _assemblies[0].pitch * _assemblies[0].side_gap +
                      _assemblies[0].side_gap * _assemblies[0].side_gap;
  }
  else if (subch_type == EChannelType::EDGE)
  {
    standard_area = 0.5 * _assemblies[0].pitch * _assemblies[0].pitch;
    rod_area = 0.5 * 0.25 * libMesh::pi * _assemblies[0].pin_diameter * _assemblies[0].pin_diameter;
    additional_area = _assemblies[0].pitch * _assemblies[0].side_gap;
  }
  else
  {
    standard_area = _assemblies[0].pitch * _assemblies[0].pitch;
    rod_area = 0.25 * libMesh::pi * _assemblies[0].pin_diameter * _assemblies[0].pin_diameter;
  }

  Real flow_area = standard_area + additional_area - rod_area;

  unsigned int blockage_index = 0;
  for (const auto & i_blockage : _assemblies[0].index_blockage)
  {
    if (i_chan == i_blockage && z >= _assemblies[0].z_blockage.front() &&
        z <= _assemblies[0].z_blockage.back())
      flow_area *= _assemblies[0].reduction_blockage[blockage_index];
    blockage_index++;
  }

  return flow_area;
}

Real
QuadSubChannelMesh::getSubchannelWettedPerimeter(unsigned int i_chan) const
{
  const Real rod_circumference = libMesh::pi * _assemblies[0].pin_diameter;
  const auto subch_type = getSubchannelType(i_chan);

  if (subch_type == EChannelType::CORNER)
    return 0.25 * rod_circumference + _assemblies[0].pitch + 2.0 * _assemblies[0].side_gap;
  else if (subch_type == EChannelType::EDGE)
    return 0.5 * rod_circumference + _assemblies[0].pitch;
  else
    return rod_circumference;
}

unsigned int
QuadSubChannelMesh::getSubchannelIndexFromPoint(const Point & p) const
{
  Real offset_x = (_assemblies[0].nx - 1) * _assemblies[0].pitch / 2.0;
  Real offset_y = (_assemblies[0].ny - 1) * _assemblies[0].pitch / 2.0;
  unsigned int i = (p(0) + offset_x + 0.5 * _assemblies[0].pitch) / _assemblies[0].pitch;
  unsigned int j = (p(1) + offset_y + 0.5 * _assemblies[0].pitch) / _assemblies[0].pitch;
  return j * _assemblies[0].nx + i;
}

unsigned int
QuadSubChannelMesh::channelIndex(const Point & pt) const
{
  // this is identical to getSubchannelIndexFromPoint, but when it is given a point "outside" the
  // normal subchannel geometry (i.e. a point that lies in a gap around the lattice) we still report
  // a valid subchannel index this is needed for transferring the solution onto a visualization mesh

  Real offset_x = (_assemblies[0].nx - 1) * _assemblies[0].pitch / 2.0;
  Real offset_y = (_assemblies[0].ny - 1) * _assemblies[0].pitch / 2.0;
  int i = (pt(0) + offset_x + 0.5 * _assemblies[0].pitch) / _assemblies[0].pitch;
  int j = (pt(1) + offset_y + 0.5 * _assemblies[0].pitch) / _assemblies[0].pitch;

  i = std::max(0, i);
  i = std::min(i, (int)(_assemblies[0].nx - 1));

  j = std::max(0, j);
  j = std::min(j, (int)(_assemblies[0].ny - 1));

  return j * _assemblies[0].nx + i;
}

unsigned int
QuadSubChannelMesh::getPinIndexFromPoint(const Point & p) const
{
  if (_assemblies[0].n_pins == 0)
    mooseError(name(), ": Cannot compute a pin index because this mesh has no pins.");

  Real offset_x = (_assemblies[0].nx - 2) * _assemblies[0].pitch / 2.0;
  Real offset_y = (_assemblies[0].ny - 2) * _assemblies[0].pitch / 2.0;
  unsigned int i = (p(0) + offset_x) / _assemblies[0].pitch;
  unsigned int j = (p(1) + offset_y) / _assemblies[0].pitch;
  return j * (_assemblies[0].nx - 1) + i;
}

unsigned int
QuadSubChannelMesh::pinIndex(const Point & p) const
{
  if (_assemblies[0].n_pins == 0)
    mooseError(name(), ": Cannot compute a pin index because this mesh has no pins.");

  Real offset_x = (_assemblies[0].nx - 2) * _assemblies[0].pitch / 2.0;
  Real offset_y = (_assemblies[0].ny - 2) * _assemblies[0].pitch / 2.0;
  unsigned int i = (p(0) + offset_x) / _assemblies[0].pitch;
  unsigned int j = (p(1) + offset_y) / _assemblies[0].pitch;
  return j * (_assemblies[0].nx - 1) + i;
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
