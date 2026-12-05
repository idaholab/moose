//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMScalarCouplingKernel.h"
#include "MFEMProblem.h"

InputParameters
MFEMScalarCouplingKernel::validParams()
{
  InputParameters params = MFEMKernel::validParams();
  params.addClassDescription(
      "Base class for kernels coupling an MFEM field variable and an MFEM scalar variable.");
  params.addRequiredParam<VariableName>(
      "trial_variable",
      "The trial variable this kernel is acting on. Exactly one of 'variable' and "
      "'trial_variable' must be an MFEM scalar variable.");
  return params;
}

MFEMScalarCouplingKernel::MFEMScalarCouplingKernel(const InputParameters & parameters)
  : MFEMKernel(parameters, fieldVariableName(parameters)),
    _trial_var_name(getParam<VariableName>("trial_variable")),
    _scalar_test(getMFEMProblem().getProblemData().scalar_variables.Has(_test_var_name))
{
  if (_scalar_test &&
      getMFEMProblem().getProblemData().time_derivative_map.isTimeDerivative(_test_var_name))
    paramError("variable",
               "'",
               _test_var_name,
               "' is the time derivative of a scalar variable, so has no equation of its own.");
}

const VariableName &
MFEMScalarCouplingKernel::fieldVariableName(const InputParameters & parameters)
{
  const auto & problem = cast_ref<const MFEMProblem &>(
      *parameters.getCheckedPointerParam<SubProblem *>("_subproblem"));
  const auto & scalar_variables = problem.getProblemData().scalar_variables;
  const auto & test_var_name = parameters.get<VariableName>("variable");
  const auto & trial_var_name = parameters.get<VariableName>("trial_variable");
  const bool scalar_test = scalar_variables.Has(test_var_name);
  if (scalar_test == scalar_variables.Has(trial_var_name))
    parameters.paramError("trial_variable",
                          "Exactly one of 'variable' and 'trial_variable' must be an MFEM scalar "
                          "variable.");
  return scalar_test ? trial_var_name : test_var_name;
}

#endif
