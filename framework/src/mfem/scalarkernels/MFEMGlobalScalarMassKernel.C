//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMGlobalScalarMassKernel.h"
#include "MFEMProblem.h"

registerMooseObject("MooseApp", MFEMGlobalScalarMassKernel);
registerMooseObjectAliased("MooseApp", MFEMGlobalScalarMassKernel, "MFEMScalarMassKernel");

InputParameters
MFEMGlobalScalarMassKernel::validParams()
{
  InputParameters params = MFEMGlobalScalarKernel::validParams();
  params.addClassDescription(
      "Adds the term $k s$ to the left hand side of the equation of an MFEM global scalar "
      "variable, where $s$ is a global scalar variable and $k$ a scalar coefficient.");
  params.addParam<VariableName>(
      "trial_variable",
      "Global scalar variable $s$ multiplied by the coefficient. Defaults to 'variable'.");
  params.addParam<MFEMScalarCoefficientName>(
      "coefficient", "1.", "Name of scalar coefficient $k$.");
  // Set separately, as adding the parameter appends a list of functor types that includes those
  // that are not accepted
  params.setDocString(
      "coefficient",
      "Name of scalar coefficient $k$: a number, function or postprocessor, or a material "
      "property defined by one of these without block restriction. Functions are evaluated at the "
      "origin and, in transient problems, at the end of the timestep.");
  return params;
}

MFEMGlobalScalarMassKernel::MFEMGlobalScalarMassKernel(const InputParameters & parameters)
  : MFEMGlobalScalarKernel(parameters),
    _trial_var_name(isParamValid("trial_variable") ? getParam<VariableName>("trial_variable")
                                                   : _test_var_name),
    _coef(getMeshIndependentCoefficient("coefficient"))
{
  if (!getMFEMProblem().getProblemData().global_scalar_variables.Has(_trial_var_name))
    paramError("trial_variable", "'", _trial_var_name, "' is not an MFEM global scalar variable.");
}

#endif
