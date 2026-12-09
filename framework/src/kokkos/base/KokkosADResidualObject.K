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

#include "KokkosADResidualObject.h"

#include "FEProblemBase.h"
#include "MooseVariableBase.h"
#include "SystemBase.h"

namespace Moose::Kokkos
{

unsigned int
ADSlotSetup::add(const Variable & var, const bool gradient)
{
  _requests.push_back({var, gradient});
  return _requests.size() - 1;
}

unsigned int
ADSlotSetup::addProperty(const std::unordered_map<SubdomainID, std::vector<ADSlotBlock>> & inputs)
{
  _property_requests.push_back(&inputs);
  return _property_requests.size() - 1;
}

bool
ADSlotSetup::coupled(const Variable & ivar,
                     const unsigned int icomp,
                     const unsigned int sys,
                     const unsigned int var) const
{
  const auto & residual_var = *const_cast<Variable &>(ivar).mooseVar(icomp);
  const auto & problem = residual_var.sys().feProblem();
  const auto residual_sys = residual_var.sys().number();

  return sys == residual_sys && problem.areCoupled(ivar.var(icomp), var, residual_sys);
}

bool
ADSlotSetup::seeded(const Variable * ivar,
                    const unsigned int icomp,
                    const Variable & var,
                    const unsigned int comp) const
{
  // Derivatives exist with respect to the current state of nonlinear variables
  if (!var.coupled() || var.old())
    return false;

  const auto * moose_var = const_cast<Variable &>(var).mooseVar(comp);
  if (moose_var->kind() != Moose::VarKindType::VAR_SOLVER)
    return false;

  // A residual object differentiates with respect to the variables of the residual system that the
  // coupling matrix couples to the residual component
  return !ivar || coupled(*ivar, icomp, var.sys(comp), var.var(comp));
}

void
ADSlotSetup::assign(const MooseObject & object, const Variable & ivar, const unsigned int max_slots)
{
  assignSlots(object, &ivar, max_slots, max_slots, Variable(), nullptr);
}

void
ADSlotSetup::assign(const MooseObject & object,
                    const Variable & ivar,
                    const unsigned int max_slots,
                    const unsigned int max_displaced_slots,
                    const Variable & displacements,
                    const Mesh & mesh)
{
  assignSlots(object, &ivar, max_slots, max_displaced_slots, displacements, &mesh);
}

void
ADSlotSetup::assign(const MooseObject & object,
                    const unsigned int max_slots,
                    const unsigned int max_displaced_slots,
                    const Variable & displacements,
                    const Mesh & mesh)
{
  assignSlots(object, nullptr, max_slots, max_displaced_slots, displacements, &mesh);
}

void
ADSlotSetup::assignSlots(const MooseObject & object,
                         const Variable * ivar,
                         const unsigned int max_slots,
                         const unsigned int max_displaced_slots,
                         const Variable & displacements,
                         const Mesh * mesh)
{
  libmesh_assert(mesh || _property_requests.empty());

  const unsigned int components = ivar ? ivar->components() : 1;
  _tables.create(components,
                 _requests.size(),
                 _property_requests.size(),
                 mesh ? mesh->getNumSubdomains() : 0);

  // The displacement components that the object carries: those of the current configuration, or
  // those that the properties it reads depend on
  std::vector<std::pair<unsigned int, unsigned int>> displacement_components;

  if (displacements.coupled())
    for (const auto c : make_range(displacements.components()))
      displacement_components.emplace_back(displacements.sys(c), displacements.var(c));

  for (const auto * const request : _property_requests)
    for (const auto & [_, inputs] : *request)
      for (const auto & input : inputs)
        if (input.displacement_component != libMesh::invalid_uint)
        {
          if (displacement_components.empty())
            displacement_components.resize(AD_DISPLACEMENT_SLOTS /
                                               (AD_VALUE_SLOTS + AD_GRADIENT_SLOTS),
                                           {libMesh::invalid_uint, libMesh::invalid_uint});

          auto & component = displacement_components[input.displacement_component];
          if (component.first == libMesh::invalid_uint)
            component = {input.sys, input.var};
          else if (component != std::make_pair(input.sys, input.var))
            object.mooseError("An AD material property read by this object depends on a "
                              "displacement variable that differs from the displacement of the "
                              "same component of another property or of the object.");
        }

  // Trailing unused components of a property dependence are dropped
  while (!displacement_components.empty() &&
         displacement_components.back().first == libMesh::invalid_uint)
    displacement_components.pop_back();

  for (const auto icomp : make_range(components))
  {
    for (const auto r : index_range(_requests))
    {
      const auto & [var, gradient] = _requests[r];
      const auto comp = var.components() > 1 ? icomp : 0;

      _tables.setAccessorFirst(icomp,
                               r,
                               seeded(ivar, icomp, var, comp)
                                   ? _tables.add(icomp, var.sys(comp), var.var(comp), gradient)
                                   : libMesh::invalid_uint);
    }

    // Inputs of the AD material properties that the object reads, other than displacements, share
    // the slot blocks of the accessors reading the same quantity. A residual object drops the
    // inputs that the coupling matrix leaves uncoupled to the residual component. Displacement
    // inputs map to the displacement slots below.
    struct PropertyMap
    {
      unsigned int property;
      SubdomainID subdomain;
      std::vector<unsigned int> slots;
    };
    std::vector<PropertyMap> property_maps;

    for (const auto p : index_range(_property_requests))
      for (const auto & [subdomain, inputs] : *_property_requests[p])
      {
        unsigned int width = 0;
        for (const auto & input : inputs)
          width =
              std::max(width, input.first + (input.gradient ? AD_GRADIENT_SLOTS : AD_VALUE_SLOTS));

        std::vector<unsigned int> slots(width, libMesh::invalid_uint);

        for (const auto & input : inputs)
        {
          if (input.displacement_component != libMesh::invalid_uint ||
              (ivar && !coupled(*ivar, icomp, input.sys, input.var)))
            continue;

          const auto first = _tables.add(icomp, input.sys, input.var, input.gradient);
          for (const auto k : make_range(input.gradient ? AD_GRADIENT_SLOTS : AD_VALUE_SLOTS))
            slots[input.first + k] = first + k;
        }

        property_maps.push_back({static_cast<unsigned int>(p), subdomain, std::move(slots)});
      }

    if (_tables.numSlots(icomp) > max_slots)
      object.mooseError("The pointwise AD computation of this object reads ",
                        _tables.numSlots(icomp),
                        " derivative slots, more than its declared max_ad_slots of ",
                        max_slots,
                        ". Increase max_ad_slots in the class to the number of value and gradient "
                        "slots its computation depends on.");

    if (!displacement_components.empty())
    {
      std::vector<bool> seeded_components(displacement_components.size());
      for (const auto c : index_range(displacement_components))
      {
        const auto [sys, var] = displacement_components[c];

        if (sys == libMesh::invalid_uint)
          seeded_components[c] = false;
        else if (displacements.coupled())
          seeded_components[c] = seeded(ivar, icomp, displacements, c);
        else
          seeded_components[c] = !ivar || coupled(*ivar, icomp, sys, var);
      }

      // Unseeded displacements carry no derivatives. Without displacement slots in any component
      // the object dispatches the narrower instantiation, whose plain geometry already includes
      // the displacements.
      if (std::find(seeded_components.begin(), seeded_components.end(), true) !=
          seeded_components.end())
      {
        // The displacement slots follow the max_ad_slots of the accessors, so that their position
        // is the same for every object of a class
        _tables.reserve(icomp, max_slots);
        _tables.addDisplacements(icomp, displacement_components, seeded_components);
      }
    }

    for (auto & [p, subdomain, slots] : property_maps)
    {
      for (const auto & input : libmesh_map_find(*_property_requests[p], subdomain))
        if (const auto c = input.displacement_component; c != libMesh::invalid_uint)
          if (const auto first = _tables.hostDisplacementFirst(icomp, c);
              first != libMesh::invalid_uint)
          {
            const auto block_first = input.gradient ? first + AD_VALUE_SLOTS : first;
            for (const auto k : make_range(input.gradient ? AD_GRADIENT_SLOTS : AD_VALUE_SLOTS))
              slots[input.first + k] = block_first + k;
          }

      _tables.setPropertySlots(icomp, p, mesh->getContiguousSubdomainID(subdomain), slots);
    }
  }

  // One launch serves every component, so every component gets the dual slots of the
  // instantiation carrying the displacement derivatives when one of them has displacement slots
  if (_tables.hasDisplacements())
    for (const auto icomp : make_range(components))
      assignDualSlots(object, icomp, max_displaced_slots, displacements.coupled());

  _tables.finalize();
}

void
ADSlotSetup::assignDualSlots(const MooseObject & object,
                             const unsigned int icomp,
                             const unsigned int max_displaced_slots,
                             const bool displaced)
{
  std::vector<ADDualSlot> slots;
  std::vector<unsigned int> accessor_dual(_requests.size(), libMesh::invalid_uint);
  std::vector<unsigned int> property_dual(_property_requests.size(), libMesh::invalid_uint);
  unsigned int position_dual = libMesh::invalid_uint;

  for (const auto r : index_range(_requests))
  {
    const auto first = _tables.hostAccessorFirst(icomp, r);

    if (_requests[r].gradient)
    {
      // The gradient on the configuration varies with the displacements. On the current
      // configuration, a gradient accessor without derivatives of its own also holds dual slots.
      if (first == libMesh::invalid_uint && !displaced)
        continue;

      accessor_dual[r] = slots.size();
      for (const auto k : make_range(AD_GRADIENT_SLOTS))
        slots.push_back({ADDualSlot::Kind::GRADIENT, first, k});
    }
    else if (first != libMesh::invalid_uint)
    {
      // Value accessors of one true slot share its dual slot, with their own seeds
      for (const auto s : index_range(slots))
        if (slots[s].kind == ADDualSlot::Kind::VALUE && slots[s].target == first)
          accessor_dual[r] = s;

      if (accessor_dual[r] == libMesh::invalid_uint)
      {
        accessor_dual[r] = slots.size();
        slots.push_back({ADDualSlot::Kind::VALUE, first});
      }
    }
  }

  for (const auto p : index_range(_property_requests))
  {
    property_dual[p] = slots.size();
    slots.push_back({ADDualSlot::Kind::PROPERTY, static_cast<unsigned int>(p)});
  }

  if (slots.size() > max_displaced_slots)
    object.mooseError("The pointwise AD computation of this object on the current configuration "
                      "reads ",
                      slots.size(),
                      " intermediate slots, more than its max_ad_displaced_slots of ",
                      max_displaced_slots,
                      ". Increase max_ad_displaced_slots in the class to three for each gradient "
                      "accessor, one for each value accessor and each AD material property, and "
                      "three for the position, or remove it to take the default.");

  // The position slots follow when they fit, which the default bound provides for
  if (displaced && slots.size() + AD_POSITION_SLOTS <= max_displaced_slots)
  {
    position_dual = slots.size();
    for (const auto c : make_range(AD_POSITION_SLOTS))
      slots.push_back({ADDualSlot::Kind::POSITION, c});
  }

  slots.resize(max_displaced_slots);
  _tables.setDualSlots(icomp, slots, accessor_dual, property_dual, position_dual);
}

} // namespace Moose::Kokkos
