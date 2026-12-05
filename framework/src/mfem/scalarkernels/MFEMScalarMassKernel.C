//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMScalarMassKernel.h"
#include "MFEMProblem.h"

registerMooseObject("MooseApp", MFEMScalarMassKernel);

InputParameters
MFEMScalarMassKernel::validParams()
{
  InputParameters params = MFEMScalarKernel::validParams();
  params.addClassDescription("Adds the term $k t$ to the equation of an MFEM scalar variable, "
                             "where $t$ is a scalar variable.");
  params.addParam<VariableName>(
      "trial_variable",
      "Scalar variable $t$ multiplied by the coefficient. Defaults to 'variable'.");
  params.addParam<mfem::real_t>("coefficient", 1.0, "Coefficient $k$.");
  return params;
}

MFEMScalarMassKernel::MFEMScalarMassKernel(const InputParameters & parameters)
  : MFEMScalarKernel(parameters),
    _trial_var_name(isParamValid("trial_variable") ? getParam<VariableName>("trial_variable")
                                                   : _test_var_name),
    _coefficient(getParam<mfem::real_t>("coefficient"))
{
  if (!getMFEMProblem().getProblemData().scalar_variables.Has(_trial_var_name))
    paramError("trial_variable", "'", _trial_var_name, "' is not an MFEM scalar variable.");
}

#endif
