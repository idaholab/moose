//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ImmersedMeasureReaction.h"
#include "ADUtils.h"

registerMooseObject("ImmersedBoundaryMethodTestApp", ImmersedMeasureReaction);

InputParameters
ImmersedMeasureReaction::validParams()
{
  auto params = ADKernel::validParams();
  params.addClassDescription("Check the undisplaced AD volume weights and apply a unit reaction.");
  return params;
}

ADReal
ImmersedMeasureReaction::computeQpResidual()
{
  if (raw_value(_ad_JxW[_qp]) != _JxW[_qp])
    mooseError("The AD and ordinary volume weights differ.");
  return _u[_qp] * _test[_i][_qp];
}
