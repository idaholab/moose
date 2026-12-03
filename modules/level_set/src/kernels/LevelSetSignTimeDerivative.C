//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "LevelSetSignTimeDerivative.h"
#include "LevelSetSmoothedSign.h"
#include "LevelSetOneStepScheme.h"
#include "SystemBase.h"

registerMooseObject("LevelSetApp", LevelSetSignTimeDerivative);

InputParameters
LevelSetSignTimeDerivative::validParams()
{
  InputParameters params = ADTimeKernelValue::validParams();
  params.addClassDescription(
      "The time derivative of the smoothed sign of a level set, $(S(u) - S(u_{old})) / \\Delta t$, "
      "which conserves the integral of $S(u)$ exactly.");
  params.addRequiredRangeCheckedParam<Real>(
      "epsilon",
      "epsilon > 0",
      "The half width of the interface, across which S(u) goes from -1 to 1.");
  return params;
}

LevelSetSignTimeDerivative::LevelSetSignTimeDerivative(const InputParameters & parameters)
  : ADTimeKernelValue(parameters), _epsilon(getParam<Real>("epsilon")), _u_old(_var.slnOld())
{
}

void
LevelSetSignTimeDerivative::initialSetup()
{
  // The difference of S over the step stands in for u_dot, which is exact only for one-step schemes
  if (!LevelSet::isOneStepScheme(_sys.queryTimeIntegrator(_var.number())))
    mooseError("LevelSetSignTimeDerivative requires the implicit-euler or crank-nicolson scheme.");
}

ADReal
LevelSetSignTimeDerivative::precomputeQpResidual()
{
  // The scaling of u - u_old in u_dot: 1 / dt for implicit Euler and 2 / dt for Crank-Nicolson,
  // whose other residuals are summed at the new and old times rather than averaged
  return _sys.duDotDu(_var.number()) * (LevelSet::smoothedSign(_u[_qp], _epsilon) -
                                        LevelSet::smoothedSign(_u_old[_qp], _epsilon));
}
