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
ADSlotTables::create(const unsigned int components,
                     const unsigned int accessors,
                     const unsigned int properties,
                     const unsigned int subdomains)
{
  _host_blocks.assign(components, {});
  _num_slots.assign(components, 0);
  _host_accessor_first.assign(components * accessors, libMesh::invalid_uint);
  _num_accessors = accessors;
  // A subdomain where a property has no inputs keeps an empty map
  _host_property_slots.assign(components * properties * subdomains, {});
  _num_properties = properties;
  _num_subdomains = subdomains;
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
ADSlotTables::setPropertySlots(const unsigned int comp,
                               const unsigned int property,
                               const unsigned int subdomain,
                               const std::vector<unsigned int> & slots)
{
  libmesh_assert_less(property, _num_properties);
  libmesh_assert_less(subdomain, _num_subdomains);
  libmesh_vector_at(_host_property_slots, propertyMap(comp, property, subdomain)) = slots;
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

  std::vector<unsigned int> property_slots;
  std::vector<unsigned int> property_offsets{0};
  for (const auto & map : _host_property_slots)
  {
    property_slots.insert(property_slots.end(), map.begin(), map.end());
    property_offsets.push_back(property_slots.size());
  }

  _blocks = blocks;
  _block_offsets = offsets;
  _accessor_first = _host_accessor_first;
  _property_offsets = property_offsets;
  _property_slots = property_slots;
}

} // namespace Moose::Kokkos
