//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "MeshAlignmentBase.h"

#include "libmesh/elem.h"
#include "libmesh/parallel.h"

#include <set>

namespace
{
/// Returns the concatenation of the vectors of all processes, in order of process ID
template <typename T>
std::vector<T>
gatherAll(const Parallel::Communicator & comm, std::vector<T> v)
{
  comm.allgather(v, /*identical_buffer_sizes=*/false);
  return v;
}

/// Returns the concatenation of the vectors of points of all processes, in order of process ID
std::vector<Point>
gatherAll(const Parallel::Communicator & comm, const std::vector<Point> & points)
{
  // Points are communicated as their coordinates
  std::vector<Real> coords;
  for (const auto & p : points)
    for (const auto d : make_range(3u))
      coords.push_back(p(d));
  comm.allgather(coords, /*identical_buffer_sizes=*/false);

  std::vector<Point> all_points;
  for (const auto i : make_range(coords.size() / 3))
    all_points.emplace_back(coords[3 * i], coords[3 * i + 1], coords[3 * i + 2]);
  return all_points;
}

/// Replaces the node IDs and points by those of all processes, with each node once
void
gatherUniqueNodes(const Parallel::Communicator & comm,
                  std::vector<dof_id_type> & node_ids,
                  std::vector<Point> & node_points)
{
  const auto all_ids = gatherAll(comm, node_ids);
  const auto all_points = gatherAll(comm, node_points);
  node_ids.clear();
  node_points.clear();
  std::set<dof_id_type> seen;
  for (const auto i : index_range(all_ids))
    if (seen.insert(all_ids[i]).second)
    {
      node_ids.push_back(all_ids[i]);
      node_points.push_back(all_points[i]);
    }
}

/// Replaces the element IDs and points by those of all processes, with each element once
void
gatherUniqueElems(const Parallel::Communicator & comm,
                  std::vector<dof_id_type> & elem_ids,
                  std::vector<Point> & elem_points)
{
  const auto all_ids = gatherAll(comm, elem_ids);
  const auto all_points = gatherAll(comm, elem_points);
  elem_ids.clear();
  elem_points.clear();
  std::set<dof_id_type> seen;
  for (const auto i : index_range(all_ids))
    if (seen.insert(all_ids[i]).second)
    {
      elem_ids.push_back(all_ids[i]);
      elem_points.push_back(all_points[i]);
    }
}

/// Replaces the element IDs, side IDs, and points by those of all processes, with each side once
void
gatherUniqueSides(const Parallel::Communicator & comm,
                  std::vector<dof_id_type> & elem_ids,
                  std::vector<unsigned short int> & side_ids,
                  std::vector<Point> & side_points)
{
  const auto all_elem_ids = gatherAll(comm, elem_ids);
  const auto all_side_ids = gatherAll(comm, side_ids);
  const auto all_points = gatherAll(comm, side_points);
  elem_ids.clear();
  side_ids.clear();
  side_points.clear();
  std::set<std::pair<dof_id_type, unsigned short int>> seen;
  for (const auto i : index_range(all_elem_ids))
    if (seen.emplace(all_elem_ids[i], all_side_ids[i]).second)
    {
      elem_ids.push_back(all_elem_ids[i]);
      side_ids.push_back(all_side_ids[i]);
      side_points.push_back(all_points[i]);
    }
}
}

MeshAlignmentBase::MeshAlignmentBase(const MooseMesh & mesh)
  : _mesh(mesh), _meshes_are_aligned(false)
{
}

void
MeshAlignmentBase::extractFrom1DElements(std::vector<dof_id_type> & elem_ids,
                                         std::vector<Point> & elem_points,
                                         std::vector<dof_id_type> & node_ids,
                                         std::vector<Point> & node_points) const
{
  elem_points.clear();
  node_ids.clear();
  node_points.clear();

  for (const auto & elem_id : elem_ids)
  {
    const Elem * elem = _mesh.elemPtr(elem_id);
    elem_points.push_back(elem->vertex_average());

    for (const auto j : elem->node_index_range())
    {
      const Node & node = elem->node_ref(j);
      const auto node_id = node.id();
      if (std::find(node_ids.begin(), node_ids.end(), node_id) == node_ids.end())
      {
        node_ids.push_back(node_id);
        node_points.push_back(node);
      }
    }
  }

  // With a distributed mesh, each process only sees the elements that it owns or ghosts, but the
  // meshes can only be aligned using all of the elements
  if (_mesh.comm().size() > 1)
  {
    gatherUniqueElems(_mesh.comm(), elem_ids, elem_points);
    gatherUniqueNodes(_mesh.comm(), node_ids, node_points);
  }
}

void
MeshAlignmentBase::extractFromBoundaryInfo(
    const std::vector<std::tuple<dof_id_type, unsigned short int>> & boundary_info,
    std::vector<dof_id_type> & elem_ids,
    std::vector<unsigned short int> & side_ids,
    std::vector<Point> & side_points,
    std::vector<dof_id_type> & node_ids,
    std::vector<Point> & node_points) const
{
  elem_ids.clear();
  side_ids.clear();
  side_points.clear();
  node_ids.clear();
  node_points.clear();

  for (const auto & elem_id_and_side : boundary_info)
  {
    auto elem_id = std::get<0>(elem_id_and_side);
    elem_ids.push_back(elem_id);

    auto side = std::get<1>(elem_id_and_side);
    side_ids.push_back(side);

    const Elem * elem = _mesh.elemPtr(elem_id);
    const Elem * side_elem = elem->build_side_ptr(side).release();
    const Point side_center = side_elem->vertex_average();
    side_points.push_back(side_center);

    for (const auto j : side_elem->node_index_range())
    {
      const Node & node = side_elem->node_ref(j);
      const auto node_id = node.id();
      if (std::find(node_ids.begin(), node_ids.end(), node_id) == node_ids.end())
      {
        node_ids.push_back(node_id);
        node_points.push_back(node);
      }
    }
    delete side_elem;
  }

  // With a distributed mesh, each process only sees the elements that it owns or ghosts, but the
  // meshes can only be aligned using all of the sides
  if (_mesh.comm().size() > 1)
  {
    gatherUniqueSides(_mesh.comm(), elem_ids, side_ids, side_points);
    gatherUniqueNodes(_mesh.comm(), node_ids, node_points);
  }
}
