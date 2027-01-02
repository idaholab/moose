//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "LevelSetAdvectionSUPG.h"

registerMooseObject("LevelSetApp", LevelSetAdvectionSUPG);

InputParameters
LevelSetAdvectionSUPG::validParams()
{
  InputParameters params = ADKernelGrad::validParams();
  params.addClassDescription(
      "SUPG stablization term for the advection portion of the level set equation.");
  params.addRequiredCoupledVar("velocity", "Velocity vector variable.");
  params.addParam<bool>(
      "conservative_form",
      false,
      "Use the residual of the conservative form, "
      "$\\vec{v}\\cdot\\nabla u + u\\nabla\\cdot\\vec{v}$; set it to match LevelSetAdvection.");
  return params;
}

LevelSetAdvectionSUPG::LevelSetAdvectionSUPG(const InputParameters & parameters)
  : ADKernelGrad(parameters),
    _velocity(adCoupledVectorValue("velocity")),
    _grad_velocity(getParam<bool>("conservative_form") ? &adCoupledVectorGradient("velocity")
                                                       : nullptr)
{
}

ADRealVectorValue
LevelSetAdvectionSUPG::precomputeQpResidual()
{
  ADReal tau =
      _current_elem->hmin() /
      (2 * (_velocity[_qp] + RealVectorValue(libMesh::TOLERANCE * libMesh::TOLERANCE)).norm());
  ADReal residual = _velocity[_qp] * _grad_u[_qp];
  if (_grad_velocity)
    residual += _u[_qp] * (*_grad_velocity)[_qp].tr();
  return (tau * _velocity[_qp]) * residual;
}
