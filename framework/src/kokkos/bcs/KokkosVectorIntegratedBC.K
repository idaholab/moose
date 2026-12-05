//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "KokkosVectorIntegratedBC.h"

namespace Moose::Kokkos
{

InputParameters
VectorIntegratedBC::validParams()
{
  InputParameters params = IntegratedBCBase::validParams();
  return params;
}

VectorIntegratedBC::VectorIntegratedBC(const InputParameters & parameters)
  : IntegratedBCBase(parameters, Moose::VarFieldType::VAR_FIELD_VECTOR),
    _test(),
    _grad_test(),
    _phi(),
    _grad_phi(),
    _u(*_vars[0]),
    _grad_u(*_vars[0])
{
  if (_vars.size() > 1)
    paramError("variables", "Multiple variables are not supported by Kokkos VectorIntegratedBC.");

  addMooseVariableDependency(_vars);
}

void
VectorIntegratedBC::computeResidual()
{
  computePrecomputedResidual(numKokkosBoundarySides(), kokkosAssembly().getMaxQpsPerSide());
}

void
VectorIntegratedBC::computeJacobian()
{
  computePrecomputedJacobian(
      numKokkosBoundarySides(), kokkosAssembly().getMaxQpsPerSide(), supports_scalar_jacobian);
}

} // namespace Moose::Kokkos
