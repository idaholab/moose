//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SubChannelMesh.h"

#include <algorithm>

InputParameters
SubChannelMesh::validParams()
{
  InputParameters params = MooseMesh::validParams();
  params.addClassDescription("Base class for all mesh containers");
  return params;
}

SubChannelMesh::SubChannelMesh(const InputParameters & params) : MooseMesh(params) {}

SubChannelMesh::SubChannelMesh(const SubChannelMesh & other_mesh)
  : MooseMesh(other_mesh),
    _pin_mesh_exist(other_mesh._pin_mesh_exist),
    _duct_mesh_exist(other_mesh._duct_mesh_exist),
    _chan_to_duct_node_map(other_mesh._chan_to_duct_node_map),
    _duct_node_to_chan_map(other_mesh._duct_node_to_chan_map)
{
}

void
SubChannelMesh::generateZGrid(Real unheated_length_entry,
                              Real heated_length,
                              Real unheated_length_exit,
                              unsigned int n_cells,
                              std::vector<Real> & z_grid)
{
  Real L = unheated_length_entry + heated_length + unheated_length_exit;
  Real dz = L / n_cells;
  for (const auto i : make_range(n_cells + 1))
    z_grid.push_back(dz * i);
}

unsigned int
SubChannelMesh::getZIndex(const Point & point, const unsigned int assembly) const
{
  const auto & z_grid = assemblyData(assembly).z_grid;
  if (z_grid.size() == 0)
    mooseError("_z_grid is empty.");

  if (point(2) <= z_grid[0])
    return 0;
  if (point(2) >= z_grid[z_grid.size() - 1])
    return z_grid.size() - 1;

  unsigned int lo = 0;
  unsigned int hi = z_grid.size();
  while (lo < hi)
  {
    unsigned int mid = (lo + hi) / 2;
    if (std::abs(z_grid[mid] - point(2)) < 1e-5)
      return mid;
    else if (z_grid[mid] < point(2))
      lo = mid;
    else
      hi = mid;
  }
  return lo;
}

std::pair<unsigned int, Real>
SubChannelMesh::getAxialInterpolation(Real z, unsigned int assembly) const
{
  const auto & z_grid = assemblyData(assembly).z_grid;
  mooseAssert(z_grid.size() > 1, "The axial grid needs at least one cell.");
  const auto n_cells = z_grid.size() - 1;
  if (z <= z_grid.front())
    return {0, 0.0};
  if (z >= z_grid.back())
    return {n_cells - 1, 1.0};
  // First grid point strictly above z; the cell starts one point below it
  const auto it = std::upper_bound(z_grid.begin(), z_grid.end(), z);
  const unsigned int iz = std::distance(z_grid.begin(), it) - 1;
  return {iz, (z - z_grid[iz]) / (z_grid[iz + 1] - z_grid[iz])};
}

Node *
SubChannelMesh::getDuctNodeFromChannel(Node * channel_node) const
{
  auto it = _chan_to_duct_node_map.find(channel_node);
  return (it == _chan_to_duct_node_map.end()) ? nullptr : it->second;
}

Node *
SubChannelMesh::getChannelNodeFromDuct(Node * duct_node) const
{
  auto it = _duct_node_to_chan_map.find(duct_node);
  return (it == _duct_node_to_chan_map.end()) ? nullptr : it->second;
}

void
SubChannelMesh::computeGapCenterDistances(unsigned int assembly)
{
  auto & a = assemblyData(assembly);
  const auto n_gaps = getNumOfGapsPerLayer(assembly);
  a.gap_center_distance.resize(n_gaps);
  for (const auto i_gap : make_range(n_gaps))
  {
    const auto & [i_ch, j_ch] = getGapChannels(i_gap, assembly);
    const auto & pos_i = a.subchannel_position[i_ch];
    const auto & pos_j = a.subchannel_position[j_ch];
    a.gap_center_distance[i_gap] = std::hypot(pos_i[0] - pos_j[0], pos_i[1] - pos_j[1]);
  }
}

void
SubChannelMesh::clearChannelToDuctMaps()
{
  _chan_to_duct_node_map.clear();
  _duct_node_to_chan_map.clear();
}

void
SubChannelMesh::setChannelToDuctMaps(const std::vector<Node *> & duct_nodes,
                                     const unsigned int assembly)
{
  const auto & z_grid = assemblyData(assembly).z_grid;
  const auto & subchannel_position = assemblyData(assembly).subchannel_position;
  // The subchannel positions are relative to the assembly center
  const auto & center = assemblyData(assembly).center;

  if (z_grid.empty())
    mooseError("setChannelToDuctMaps: _z_grid is empty; cannot match duct nodes by z.");

  if (subchannel_position.empty())
    mooseError("setChannelToDuctMaps: _subchannel_position is empty; cannot map "
               "duct nodes to channels.");

  for (const auto i : index_range(duct_nodes))
  {
    Node * dn = duct_nodes[i];

    // 1) Find closest subchannel center in XY
    unsigned int min_chan = 0;
    Real min_dist = std::numeric_limits<Real>::max();

    const Point ductpos((*dn)(0) - center(0), (*dn)(1) - center(1), 0.0);

    for (const auto j : index_range(subchannel_position))
    {
      const Point chanpos(subchannel_position[j][0], subchannel_position[j][1], 0.0);
      const Real dist = (chanpos - ductpos).norm();

      if (dist < min_dist)
      {
        min_dist = dist;
        min_chan = j;
      }
    }

    // 2) Find channel node at the same z using getZIndex + virtual accessor
    const unsigned int iz = getZIndex(*dn, assembly);
    Node * chan_node = getChannelNode(min_chan, iz, assembly);

    // 3) Store bidirectional mapping
    _duct_node_to_chan_map[dn] = chan_node;
    _chan_to_duct_node_map[chan_node] = dn;
  }

  assemblyData(assembly).duct_nodes = duct_nodes;
  _duct_mesh_exist = true;
}
