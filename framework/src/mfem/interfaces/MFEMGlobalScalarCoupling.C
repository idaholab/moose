//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMGlobalScalarCoupling.h"
#include "MFEMGlobalScalarVariableUtils.h"
#include "MFEMProblem.h"

namespace
{
const MFEMProblemData &
problemData(const InputParameters & parameters)
{
  return cast_ref<const MFEMProblem &>(
             *parameters.getCheckedPointerParam<SubProblem *>("_subproblem"))
      .getProblemData();
}
}

InputParameters
MFEMGlobalScalarCoupling::validParams()
{
  InputParameters params = emptyInputParameters();
  params.addRequiredParam<VariableName>(
      "trial_variable",
      "The trial variable this object is acting on. Exactly one of 'variable' and "
      "'trial_variable' must be an MFEM global scalar variable.");
  return params;
}

MFEMGlobalScalarCoupling::MFEMGlobalScalarCoupling(const InputParameters & parameters)
  : _global_scalar_test(problemData(parameters)
                            .global_scalar_variables.Has(parameters.get<VariableName>("variable"))),
    _field_var_name(
        parameters.get<VariableName>(_global_scalar_test ? "trial_variable" : "variable")),
    _global_scalar_var_name(
        parameters.get<VariableName>(_global_scalar_test ? "variable" : "trial_variable"))
{
  const auto & problem_data = problemData(parameters);
  if (problem_data.global_scalar_variables.Has(_field_var_name) ||
      !problem_data.global_scalar_variables.Has(_global_scalar_var_name))
    parameters.paramError(
        "trial_variable",
        "Exactly one of 'variable' and 'trial_variable' must be an MFEM global scalar variable.");
  if (_global_scalar_test)
    Moose::MFEM::checkGlobalScalarTestVariable(parameters, problem_data.time_derivative_map);
}

#endif
