//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ADJxWConsistencyReaction.h"
#include "ADUtils.h"

registerMooseObject("MooseTestApp", ADJxWConsistencyReaction);

InputParameters
ADJxWConsistencyReaction::validParams()
{
  InputParameters params = ADKernel::validParams();
  params.addClassDescription(
      "Applies a unit reaction and checks that the AD and ordinary volume weights agree.");
  return params;
}

ADJxWConsistencyReaction::ADJxWConsistencyReaction(const InputParameters & parameters)
  : ADKernel(parameters)
{
}

ADReal
ADJxWConsistencyReaction::computeQpResidual()
{
  if (MetaPhysicL::raw_value(_ad_JxW[_qp]) != _JxW[_qp])
    mooseError("The AD and ordinary volume weights differ.");
  return _u[_qp] * _test[_i][_qp];
}
