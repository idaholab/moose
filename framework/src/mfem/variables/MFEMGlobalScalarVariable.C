//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMGlobalScalarVariable.h"
#include "MFEMProblem.h"

registerMooseObject("MooseApp", MFEMGlobalScalarVariable);
registerMooseObjectAliased("MooseApp", MFEMGlobalScalarVariable, "MFEMScalarVariable");

InputParameters
MFEMGlobalScalarVariable::validParams()
{
  // Of the moose variable parameters, 'order' is used to check for a single component, and
  // 'initial_condition' is applied by the initial condition it creates
  InputParameters params = MFEMVariableBase::validParams();
  // MFEMProblem recognizes global scalar variables by their family, as for MOOSE variables
  params.set<MooseEnum>("family") = MooseEnum("SCALAR", "SCALAR");
  params.addClassDescription("Class for adding global scalar variables (single unknowns, not "
                             "associated with a finite element space) to MFEM problems.");
  return params;
}

MFEMGlobalScalarVariable::MFEMGlobalScalarVariable(const InputParameters & parameters)
  : MFEMVariableBase(parameters), _value(std::make_shared<mfem::Vector>(1))
{
  if (getParam<MooseEnum>("order") != "FIRST")
    paramError("order",
               "MFEM global scalar variables have a single component, so must be FIRST order.");
  *_value = 0.0;
}

#endif
