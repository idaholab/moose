//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SCMAssemblyPartitioner.h"

#include "MooseApp.h"

#include "libmesh/elem.h"

#include <algorithm>
#include <numeric>

registerMooseObject("SubChannelApp", SCMAssemblyPartitioner);

InputParameters
SCMAssemblyPartitioner::validParams()
{
  InputParameters params = MoosePartitioner::validParams();
  params.addClassDescription("Assigns all elements of each assembly of an SCM core to one rank, "
                             "balancing the element counts over the ranks.");
  return params;
}

SCMAssemblyPartitioner::SCMAssemblyPartitioner(const InputParameters & params)
  : MoosePartitioner(params)
{
}

std::unique_ptr<Partitioner>
SCMAssemblyPartitioner::clone() const
{
  return _app.getFactory().clone(*this);
}

void
SCMAssemblyPartitioner::_do_partition(MeshBase & mesh, const unsigned int n)
{
  if (!mesh.has_elem_integer("assembly_id"))
  {
    for (auto * const elem : mesh.active_element_ptr_range())
      elem->processor_id() = 0;
    return;
  }
  const auto index = mesh.get_elem_integer_index("assembly_id");

  std::vector<dof_id_type> n_elems;
  for (const auto * const elem : mesh.active_element_ptr_range())
  {
    const auto k = elem->get_extra_integer(index);
    if (k >= n_elems.size())
      n_elems.resize(k + 1, 0);
    ++n_elems[k];
  }

  // Largest assembly first, each to the rank with the fewest elements so far (the lowest such
  // rank on a tie). The stable sort keeps the assignment the same on every rank.
  std::vector<unsigned int> order(n_elems.size());
  std::iota(order.begin(), order.end(), 0);
  std::stable_sort(order.begin(),
                   order.end(),
                   [&n_elems](const auto a, const auto b) { return n_elems[a] > n_elems[b]; });
  std::vector<dof_id_type> rank_load(n, 0);
  std::vector<processor_id_type> assembly_rank(n_elems.size());
  for (const auto k : order)
  {
    const auto rank =
        std::distance(rank_load.begin(), std::min_element(rank_load.begin(), rank_load.end()));
    assembly_rank[k] = rank;
    rank_load[rank] += n_elems[k];
  }

  for (auto * const elem : mesh.active_element_ptr_range())
    elem->processor_id() = assembly_rank[elem->get_extra_integer(index)];
}
