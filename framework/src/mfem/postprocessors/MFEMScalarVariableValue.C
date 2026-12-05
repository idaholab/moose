//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMScalarVariableValue.h"
#include "MFEMProblem.h"

registerMooseObject("MooseApp", MFEMScalarVariableValue);

InputParameters
MFEMScalarVariableValue::validParams()
{
  InputParameters params = MFEMPostprocessor::validParams();
  MFEMExecutedObject::addRequiredDependencyParam<VariableName>(
      params, "variable", "Name of the MFEM scalar variable to report.");
  params.addClassDescription("Reports the value of an MFEM scalar variable.");
  return params;
}

MFEMScalarVariableValue::MFEMScalarVariableValue(const InputParameters & parameters)
  : MFEMPostprocessor(parameters), _value(getValueOfScalarVariable())
{
}

const mfem::Vector &
MFEMScalarVariableValue::getValueOfScalarVariable()
{
  const auto & var_name = getParam<VariableName>("variable");
  if (!getMFEMProblem().getProblemData().scalar_variables.Has(var_name))
    paramError("variable", "'", var_name, "' is not an MFEM scalar variable.");
  return getMFEMProblem().getScalarVariableValue(var_name);
}

#endif
