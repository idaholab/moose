//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMScalarTimeDerivativeMassKernel.h"
#include "MFEMProblem.h"

registerMooseObject("MooseApp", MFEMScalarTimeDerivativeMassKernel);

InputParameters
MFEMScalarTimeDerivativeMassKernel::validParams()
{
  InputParameters params = MFEMScalarMassKernel::validParams();
  params.addClassDescription(
      "Adds the term $k \\dot{s}$ to the equation of an MFEM scalar "
      "variable, where $s$ is a scalar variable and $k$ a function of time.");
  params.setDocString("trial_variable",
                      "Scalar variable $s$ whose time derivative is multiplied by the coefficient. "
                      "Defaults to 'variable'.");
  return params;
}

MFEMScalarTimeDerivativeMassKernel::MFEMScalarTimeDerivativeMassKernel(
    const InputParameters & parameters)
  : MFEMScalarMassKernel(parameters),
    _var_dot_name(getMFEMProblem().getProblemData().time_derivative_map.getTimeDerivativeName(
        _trial_var_name))
{
}

#endif
