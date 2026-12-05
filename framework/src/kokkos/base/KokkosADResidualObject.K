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

bool
ADSlotSetup::seeded(const Variable & ivar,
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
  const auto & residual_var = *const_cast<Variable &>(ivar).mooseVar(icomp);
  const auto & problem = residual_var.sys().feProblem();
  const auto residual_sys = residual_var.sys().number();

  if (var.sys(comp) != residual_sys)
    return false;

  return problem.areCoupled(ivar.var(icomp), var.var(comp), residual_sys);
}

void
ADSlotSetup::assign(const MooseObject & object, const Variable & ivar, const unsigned int max_slots)
{
  _tables.create(ivar.components(), _requests.size());

  for (const auto icomp : make_range(ivar.components()))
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
