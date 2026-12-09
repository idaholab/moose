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
  _host_displacement_first.assign(components * displacement_components, libMesh::invalid_uint);
  _has_displacements = false;
  _host_dual.assign(components, {});
  _host_accessor_dual.assign(components * accessors, libMesh::invalid_uint);
  _host_property_dual.assign(components * properties, libMesh::invalid_uint);
  _host_position_dual.assign(components, libMesh::invalid_uint);
  _num_dual = 0;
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
ADSlotTables::addDisplacements(
    const unsigned int comp,
    const std::vector<std::pair<unsigned int, unsigned int>> & components,
    const std::vector<bool> & seeded)
{
  libmesh_assert_less_equal(components.size(), displacement_components);
  auto & blocks = libmesh_vector_at(_host_blocks, comp);
  auto & num_slots = libmesh_vector_at(_num_slots, comp);

  for (const auto c : make_range(static_cast<unsigned int>(components.size())))
    if (seeded[c])
    {
      const auto first = num_slots + c * (AD_VALUE_SLOTS + AD_GRADIENT_SLOTS);
      const auto [sys, var] = components[c];

      _host_displacement_first[comp * displacement_components + c] = first;
      blocks.push_back({sys, var, first, false, c});
      blocks.push_back({sys, var, first + AD_VALUE_SLOTS, true, c});
    }

  num_slots += AD_DISPLACEMENT_SLOTS;
  _has_displacements = true;
}

void
ADSlotTables::setDualSlots(const unsigned int comp,
                           const std::vector<ADDualSlot> & slots,
                           const std::vector<unsigned int> & accessor_dual,
                           const std::vector<unsigned int> & property_dual,
                           const unsigned int position_dual)
{
  libmesh_assert_equal_to(accessor_dual.size(), _num_accessors);
  libmesh_assert_equal_to(property_dual.size(), _num_properties);
  libmesh_vector_at(_host_dual, comp) = slots;
  std::copy(accessor_dual.begin(),
            accessor_dual.end(),
            _host_accessor_dual.begin() + comp * _num_accessors);
  std::copy(property_dual.begin(),
            property_dual.end(),
            _host_property_dual.begin() + comp * _num_properties);
  libmesh_vector_at(_host_position_dual, comp) = position_dual;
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

  if (!_has_displacements)
    return;

  // Every component has the same number of dual slots, padded by the slot setup, so that a
  // component without displacement slots has empty ones
  std::vector<ADDualSlot> dual;
  _num_dual = 0;
  for (const auto & component_dual : _host_dual)
    _num_dual = std::max(_num_dual, static_cast<unsigned int>(component_dual.size()));
  for (auto component_dual : _host_dual)
  {
    component_dual.resize(_num_dual);
    dual.insert(dual.end(), component_dual.begin(), component_dual.end());
  }

  _displacement_first = _host_displacement_first;
  _dual = dual;
  _accessor_dual = _host_accessor_dual;
  _property_dual = _host_property_dual;
  _position_dual = _host_position_dual;
}

} // namespace Moose::Kokkos
