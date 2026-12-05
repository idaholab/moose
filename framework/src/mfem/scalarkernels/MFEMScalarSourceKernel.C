//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMScalarSourceKernel.h"
#include "MFEMProblem.h"
#include "Function.h"

registerMooseObject("MooseApp", MFEMScalarSourceKernel);

InputParameters
MFEMScalarSourceKernel::validParams()
{
  InputParameters params = MFEMScalarKernel::validParams();
  params.addClassDescription("Adds the source $f(t)$ to the right hand side of the equation of an "
                             "MFEM scalar variable.");
  params.addRequiredParam<FunctionName>(
      "function", "Function $f$, evaluated at the origin at the time of the solve.");
  return params;
}

MFEMScalarSourceKernel::MFEMScalarSourceKernel(const InputParameters & parameters)
  : MFEMScalarKernel(parameters), _function(getFunction("function"))
{
}

mfem::real_t
MFEMScalarSourceKernel::computeLinearValue()
{
  return _function.value(getMFEMProblem().getCoefficients().getTime(), Point());
}

#endif
