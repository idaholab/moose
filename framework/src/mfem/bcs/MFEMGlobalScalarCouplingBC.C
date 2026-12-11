//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMGlobalScalarCouplingBC.h"
#include "MFEMProblem.h"
#include "MFEMGlobalScalarVariableUtils.h"

InputParameters
MFEMGlobalScalarCouplingBC::validParams()
{
  InputParameters params = MFEMBoundaryCondition::validParams();
  params.addClassDescription("Base class for boundary conditions coupling an MFEM field variable "
                             "and an MFEM global scalar variable.");
  params.addRequiredParam<VariableName>(
      "trial_variable",
      "The trial variable this boundary condition is acting on. Exactly one of 'variable' and "
      "'trial_variable' must be an MFEM global scalar variable.");
  return params;
}

MFEMGlobalScalarCouplingBC::MFEMGlobalScalarCouplingBC(const InputParameters & parameters)
  : MFEMBoundaryCondition(parameters,
                          Moose::MFEM::globalScalarCouplingFieldVariableName(parameters)),
    _trial_var_name(getParam<VariableName>("trial_variable")),
    _global_scalar_test(
        getMFEMProblem().getProblemData().global_scalar_variables.Has(_test_var_name))
{
  if (_global_scalar_test)
    Moose::MFEM::checkGlobalScalarTestVariable(
        *this, getMFEMProblem().getProblemData().time_derivative_map);
}

#endif
