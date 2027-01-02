//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "LevelSetDistancePenalty.h"
#include "LevelSetOneStepScheme.h"
#include "SystemBase.h"

registerMooseObject("LevelSetApp", LevelSetDistancePenalty);

InputParameters
LevelSetDistancePenalty::validParams()
{
  InputParameters params = ADTimeKernelGrad::validParams();
  params.addClassDescription(
      "The penalty $(\\nabla\\psi_i, \\lambda(\\nabla u - \\vec{q}))$ that drives a level set "
      "toward a signed distance, where $\\vec{q}$ is a projection of its normal. It is backward "
      "Euler under implicit Euler and Crank-Nicolson.");
  params.addRequiredRangeCheckedParam<Real>(
      "lambda", "lambda > 0", "The penalty coefficient, a velocity.");
  params.addRequiredCoupledVar("normal",
                               "The projected normal, from a LevelSetNodalNormal computed with "
                               "normalization = gradient_magnitude.");
  return params;
}

LevelSetDistancePenalty::LevelSetDistancePenalty(const InputParameters & parameters)
  : ADTimeKernelGrad(parameters),
    _lambda(getParam<Real>("lambda")),
    _normal(coupledVectorValue("normal"))
{
}

void
LevelSetDistancePenalty::initialSetup()
{
  // The scaling in precomputeQpResidual is exact only for one-step schemes
  if (!LevelSet::isOneStepScheme(_sys.queryTimeIntegrator(_var.number())))
    mooseError("LevelSetDistancePenalty requires the implicit-euler or crank-nicolson scheme.");
}

ADRealVectorValue
LevelSetDistancePenalty::precomputeQpResidual()
{
  // Crank-Nicolson neither averages nor halves a time residual, so the penalty is backward Euler,
  // damping the error CN would flip from step to step outside the band, where S' = 0. duDotDu * dt
  // is 1 for implicit Euler and 2 for CN, whose residual is 2 (u - u_old) / dt + f_new + f_old.
  return _sys.duDotDu(_var.number()) * _dt * _lambda * (_grad_u[_qp] - _normal[_qp]);
}
