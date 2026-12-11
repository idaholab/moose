//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMGlobalScalarKernel.h"
#include "MFEMProblem.h"
#include "MFEMGlobalScalarVariableUtils.h"
#include "Function.h"

InputParameters
MFEMGlobalScalarKernel::validParams()
{
  InputParameters params = MFEMObject::validParams();
  params.registerBase("ScalarKernel");
  params.registerSystemAttributeName("ScalarKernel");
  params.addRequiredParam<VariableName>(
      "variable", "Global scalar variable labelling the equation this kernel contributes to");
  return params;
}

MFEMGlobalScalarKernel::MFEMGlobalScalarKernel(const InputParameters & parameters)
  : MFEMObject(parameters), _test_var_name(getParam<VariableName>("variable"))
{
  const auto & problem_data = getMFEMProblem().getProblemData();
  if (!problem_data.global_scalar_variables.Has(_test_var_name))
    paramError("variable", "'", _test_var_name, "' is not an MFEM global scalar variable.");
  Moose::MFEM::checkGlobalScalarTestVariable(*this, problem_data.time_derivative_map);
}

mfem::real_t
MFEMGlobalScalarKernel::functionValue(const Function & function) const
{
  return function.value(getMFEMProblem().getProblemData().coefficients.getTime(), Point());
}

#endif
