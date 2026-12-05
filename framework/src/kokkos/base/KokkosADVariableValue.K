//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

// KokkosKernels must see its headers before the MOOSE Kokkos macros, as in KokkosArray.K, because
// unity builds compile this file ahead of it
#include "KokkosBlas.hpp"

#include "KokkosADVariableValue.h"

namespace Moose::Kokkos
{

void
ADSlotTables::create(const unsigned int components, const unsigned int accessors)
{
  _host_blocks.assign(components, {});
  _num_slots.assign(components, 0);
  _host_accessor_first.assign(components * accessors, libMesh::invalid_uint);
  _num_accessors = accessors;
}

unsigned int
ADSlotTables::add(const unsigned int comp,
                  const unsigned int sys,
                  const unsigned int var,
                  const bool gradient)
{
  auto & blocks = libmesh_vector_at(_host_blocks, comp);
  auto & num_slots = libmesh_vector_at(_num_slots, comp);

  // A quantity read by several accessors shares one slot block
  for (const auto & block : blocks)
    if (block.sys == sys && block.var == var && block.gradient == gradient)
      return block.first;

  const auto first = num_slots;
  blocks.push_back({sys, var, first, gradient});
  num_slots += gradient ? AD_GRADIENT_SLOTS : AD_VALUE_SLOTS;

  return first;
}

void
ADSlotTables::setAccessorFirst(const unsigned int comp,
                               const unsigned int accessor,
                               const unsigned int first)
{
  libmesh_assert_less(accessor, _num_accessors);
  libmesh_vector_at(_host_accessor_first, comp * _num_accessors + accessor) = first;
}

void
ADSlotTables::finalize()
{
  std::vector<ADSlotBlock> blocks;
  std::vector<unsigned int> offsets{0};
  for (const auto & component_blocks : _host_blocks)
  {
    blocks.insert(blocks.end(), component_blocks.begin(), component_blocks.end());
    offsets.push_back(blocks.size());
  }

  _blocks = blocks;
  _block_offsets = offsets;
  _accessor_first = _host_accessor_first;
}

} // namespace Moose::Kokkos
