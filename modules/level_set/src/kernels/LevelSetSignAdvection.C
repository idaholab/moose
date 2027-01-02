//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "LevelSetSignAdvection.h"
#include "LevelSetSmoothedSign.h"

registerMooseObject("LevelSetApp", LevelSetSignAdvection);

InputParameters
LevelSetSignAdvection::validParams()
{
  InputParameters params = ADKernelGrad::validParams();
  params.addClassDescription(
      "The advection of the smoothed sign of a level set, $-(\\nabla\\psi_i, \\vec{v} S(u))$; use "
      "LevelSetSignAdvectionBC on boundaries the flow crosses.");
  params.addRequiredRangeCheckedParam<Real>(
      "epsilon",
      "epsilon > 0",
      "The half width of the interface, across which S(u) goes from -1 to 1.");
  params.addRequiredParam<MooseFunctorName>("velocity",
                                            "The velocity, a vector variable or vector functor.");
  return params;
}

LevelSetSignAdvection::LevelSetSignAdvection(const InputParameters & parameters)
  : ADKernelGrad(parameters),
    _epsilon(getParam<Real>("epsilon")),
    _velocity(getFunctor<ADRealVectorValue>("velocity"))
{
}

ADRealVectorValue
LevelSetSignAdvection::precomputeQpResidual()
{
  return -LevelSet::smoothedSign(_u[_qp], _epsilon) *
         _velocity(Moose::ElemQpArg{_current_elem, _qp, _qrule, _q_point[_qp]},
                   Moose::currentState());
}
