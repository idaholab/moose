//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "LevelSetAdvection.h"

registerMooseObject("LevelSetApp", LevelSetAdvection);

InputParameters
LevelSetAdvection::validParams()
{
  InputParameters params = ADKernelValue::validParams();
  params.addClassDescription("Implements the level set advection equation: $\\vec{v}\\cdot\\nabla "
                             "u = 0$, where the weak form is $(\\psi_i, \\vec{v}\\cdot\\nabla u) = "
                             "0$.");
  params.addRequiredCoupledVar("velocity", "Velocity vector variable.");
  params.addParam<bool>(
      "conservative_form",
      false,
      "Add $u\\nabla\\cdot\\vec{v}$ to conserve the integral of $u$ when the discretized velocity "
      "of a divergence-free flow is not divergence-free.");
  return params;
}

LevelSetAdvection::LevelSetAdvection(const InputParameters & parameters)
  : ADKernelValue(parameters),
    _velocity(adCoupledVectorValue("velocity")),
    _grad_velocity(getParam<bool>("conservative_form") ? &adCoupledVectorGradient("velocity")
                                                       : nullptr)
{
}

ADReal
LevelSetAdvection::precomputeQpResidual()
{
  if (_grad_velocity)
    return _velocity[_qp] * _grad_u[_qp] + _u[_qp] * (*_grad_velocity)[_qp].tr();
  return _velocity[_qp] * _grad_u[_qp];
}
