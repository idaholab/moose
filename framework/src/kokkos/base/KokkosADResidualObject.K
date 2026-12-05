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
  assignSlots(object, &ivar, max_slots, nullptr);
}

void
ADSlotSetup::assign(const MooseObject & object,
                    const Variable & ivar,
                    const unsigned int max_slots,
                    const Mesh & mesh)
{
  assignSlots(object, &ivar, max_slots, &mesh);
}

void
ADSlotSetup::assign(const MooseObject & object, const unsigned int max_slots, const Mesh & mesh)
{
  assignSlots(object, nullptr, max_slots, &mesh);
}

void
ADSlotSetup::assignSlots(const MooseObject & object,
                         const Variable * ivar,
                         const unsigned int max_slots,
                         const Mesh * mesh)
{
  libmesh_assert(mesh || _property_requests.empty());

  const unsigned int components = ivar ? ivar->components() : 1;
  _tables.create(components,
                 _requests.size(),
                 _property_requests.size(),
                 mesh ? mesh->getNumSubdomains() : 0);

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

    // Inputs of the AD material properties that the object reads share the slot blocks of the
    // accessors reading the same quantity. A residual object drops the inputs that the coupling
    // matrix leaves uncoupled to the residual component.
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
          if (ivar && !coupled(*ivar, icomp, input.sys, input.var))
            continue;

          const auto first = _tables.add(icomp, input.sys, input.var, input.gradient);
          for (const auto k : make_range(input.gradient ? AD_GRADIENT_SLOTS : AD_VALUE_SLOTS))
            slots[input.first + k] = first + k;
        }

        _tables.setPropertySlots(icomp, p, mesh->getContiguousSubdomainID(subdomain), slots);
      }

    if (_tables.numSlots(icomp) > max_slots)
      object.mooseError("The pointwise AD computation of this object reads ",
                        _tables.numSlots(icomp),
                        " derivative slots, more than its declared max_ad_slots of ",
                        max_slots,
                        ". Increase max_ad_slots in the class to the number of value and gradient "
                        "slots its computation depends on.");
  }

  _tables.finalize();
}

} // namespace Moose::Kokkos
