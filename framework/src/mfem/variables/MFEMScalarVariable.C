//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMScalarVariable.h"
#include "MFEMProblem.h"
#include "MooseVariableBase.h"

registerMooseObject("MooseApp", MFEMScalarVariable);

InputParameters
MFEMScalarVariable::validParams()
{
  InputParameters params = MFEMObject::validParams();
  // Require moose variable parameters (only 'order' is used directly, to check for a single
  // component; 'initial_condition' is applied by the initial condition it creates)
  params += MooseVariableBase::validParams();
  params.addClassDescription("Class for adding scalar variables (single global unknowns, not "
                             "associated with a finite element space) to MFEM problems.");
  params.registerBase("MooseVariableBase");
  params.registerSystemAttributeName("MooseVariableBase");
  params.addParam<VariableName>(
      "time_derivative",
      "Optional name to assign to the time derivative of the variable in transient problems.");
  return params;
}

MFEMScalarVariable::MFEMScalarVariable(const InputParameters & parameters)
  : MFEMObject(parameters),
    _value(std::make_shared<mfem::Vector>(1)),
    _time_derivative_name(
        isParamValid("time_derivative")
            ? getParam<VariableName>("time_derivative")
            : VariableName(
                  getMFEMProblem().getProblemData().time_derivative_map.createTimeDerivativeName(
                      name())))
{
  if (getParam<MooseEnum>("order") != "FIRST")
    paramError("order", "MFEM scalar variables have a single component, so must be FIRST order.");
  *_value = 0.0;
}

#endif
