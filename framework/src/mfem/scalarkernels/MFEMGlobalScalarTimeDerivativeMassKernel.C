//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMGlobalScalarTimeDerivativeMassKernel.h"
#include "MFEMProblem.h"

registerMooseObject("MooseApp", MFEMGlobalScalarTimeDerivativeMassKernel);
registerMooseObjectAliased("MooseApp",
                           MFEMGlobalScalarTimeDerivativeMassKernel,
                           "MFEMScalarTimeDerivativeMassKernel");

InputParameters
MFEMGlobalScalarTimeDerivativeMassKernel::validParams()
{
  InputParameters params = MFEMGlobalScalarMassKernel::validParams();
  params.addClassDescription(
      "Adds the term $k \\dot{s}$ to the left hand side of the equation of an MFEM global scalar "
      "variable, where $s$ is a global scalar variable and $k$ a scalar coefficient.");
  params.setDocString("trial_variable",
                      "Global scalar variable $s$ whose time derivative is multiplied by the "
                      "coefficient. Defaults to 'variable'.");
  return params;
}

MFEMGlobalScalarTimeDerivativeMassKernel::MFEMGlobalScalarTimeDerivativeMassKernel(
    const InputParameters & parameters)
  : MFEMGlobalScalarMassKernel(parameters),
    _var_dot_name(getMFEMProblem().getProblemData().time_derivative_map.getTimeDerivativeName(
        _trial_var_name))
{
}

#endif
