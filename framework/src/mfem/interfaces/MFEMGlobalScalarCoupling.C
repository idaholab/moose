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

/// Whether the test variable is the global scalar variable, erroring unless exactly one of the test
/// and trial variables is.
bool
globalScalarVariableIsTest(const InputParameters & parameters)
{
  const auto & global_scalar_variables = problemData(parameters).global_scalar_variables;
  const bool is_test = global_scalar_variables.Has(parameters.get<VariableName>("variable"));
  if (is_test == global_scalar_variables.Has(parameters.get<VariableName>("trial_variable")))
    parameters.paramError(
        "trial_variable",
        "Exactly one of 'variable' and 'trial_variable' must be an MFEM global scalar variable.");
  return is_test;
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
  : _coupling_parameters(parameters),
    _global_scalar_test(globalScalarVariableIsTest(parameters)),
    _field_var_name(fieldVariableName(parameters)),
    _global_scalar_var_name(
        parameters.get<VariableName>(_global_scalar_test ? "variable" : "trial_variable"))
{
  if (_global_scalar_test)
    Moose::MFEM::CheckGlobalScalarTestVariable(parameters,
                                               problemData(parameters).time_derivative_map);
}

const VariableName &
MFEMGlobalScalarCoupling::fieldVariableName(const InputParameters & parameters)
{
  return parameters.get<VariableName>(globalScalarVariableIsTest(parameters) ? "trial_variable"
                                                                             : "variable");
}

void
MFEMGlobalScalarCoupling::checkLinearFormIsSet() const
{
  if (!_create_coupling_integrator)
    _coupling_parameters.mooseError(
        "A 'LinearForm' sub-block is required, holding the object whose "
        "linear form couples the variables.");
}

mfem::LinearFormIntegrator *
MFEMGlobalScalarCoupling::createCouplingIntegrator() const
{
  mooseAssert(_create_coupling_integrator, "The linear form coupling the variables is not set.");
  return _create_coupling_integrator();
}

#endif
