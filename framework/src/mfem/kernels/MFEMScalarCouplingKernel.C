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
#include "MFEMScalarVariableUtils.h"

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
  : MFEMKernel(parameters, Moose::MFEM::scalarCouplingFieldVariableName(parameters)),
    _trial_var_name(getParam<VariableName>("trial_variable")),
    _scalar_test(getMFEMProblem().getProblemData().scalar_variables.Has(_test_var_name))
{
  if (_scalar_test)
    Moose::MFEM::checkScalarTestVariable(*this,
                                         getMFEMProblem().getProblemData().time_derivative_map);
}

#endif
