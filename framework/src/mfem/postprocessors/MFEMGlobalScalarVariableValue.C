//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMGlobalScalarVariableValue.h"
#include "MFEMProblem.h"

registerMooseObject("MooseApp", MFEMGlobalScalarVariableValue);
registerMooseObjectAliased("MooseApp", MFEMGlobalScalarVariableValue, "MFEMScalarVariableValue");

InputParameters
MFEMGlobalScalarVariableValue::validParams()
{
  InputParameters params = MFEMPostprocessor::validParams();
  MFEMExecutedObject::addRequiredDependencyParam<VariableName>(
      params, "variable", "Name of the MFEM global scalar variable to report.");
  params.addClassDescription("Reports the value of an MFEM global scalar variable.");
  return params;
}

MFEMGlobalScalarVariableValue::MFEMGlobalScalarVariableValue(const InputParameters & parameters)
  : MFEMPostprocessor(parameters), _value(getValueOfGlobalScalarVariable())
{
}

const mfem::Vector &
MFEMGlobalScalarVariableValue::getValueOfGlobalScalarVariable()
{
  const auto & var_name = getParam<VariableName>("variable");
  if (!getMFEMProblem().getProblemData().global_scalar_variables.Has(var_name))
    paramError("variable", "'", var_name, "' is not an MFEM global scalar variable.");
  return getMFEMProblem().getGlobalScalarVariableValue(var_name);
}

#endif
