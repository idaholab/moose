//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMScalarKernel.h"
#include "MFEMProblem.h"

InputParameters
MFEMScalarKernel::validParams()
{
  InputParameters params = MFEMObject::validParams();
  params.registerBase("ScalarKernel");
  params.registerSystemAttributeName("ScalarKernel");
  params.addRequiredParam<VariableName>(
      "variable", "Scalar variable labelling the equation this kernel contributes to");
  return params;
}

MFEMScalarKernel::MFEMScalarKernel(const InputParameters & parameters)
  : MFEMObject(parameters), _test_var_name(getParam<VariableName>("variable"))
{
  const auto & problem_data = getMFEMProblem().getProblemData();
  if (!problem_data.scalar_variables.Has(_test_var_name))
    paramError("variable", "'", _test_var_name, "' is not an MFEM scalar variable.");
  if (problem_data.time_derivative_map.isTimeDerivative(_test_var_name))
    paramError("variable",
               "'",
               _test_var_name,
               "' is the time derivative of a scalar variable, so has no equation of its own.");
}

#endif
