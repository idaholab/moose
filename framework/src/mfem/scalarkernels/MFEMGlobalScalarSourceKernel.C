//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMGlobalScalarSourceKernel.h"
#include "MFEMProblem.h"

registerMooseObject("MooseApp", MFEMGlobalScalarSourceKernel);
registerMooseObjectAliased("MooseApp", MFEMGlobalScalarSourceKernel, "MFEMScalarSourceKernel");

InputParameters
MFEMGlobalScalarSourceKernel::validParams()
{
  InputParameters params = MFEMGlobalScalarKernel::validParams();
  params.addClassDescription("Adds the source $f$, a scalar coefficient, to the right hand side of "
                             "the equation of an MFEM global scalar variable.");
  params.addRequiredParam<MFEMScalarCoefficientName>(
      "coefficient",
      "Name of scalar coefficient $f$: a number, function or postprocessor, evaluated at the "
      "origin at the time of the solve.");
  return params;
}

MFEMGlobalScalarSourceKernel::MFEMGlobalScalarSourceKernel(const InputParameters & parameters)
  : MFEMGlobalScalarKernel(parameters), _coef(getMeshIndependentCoefficient("coefficient"))
{
}

#endif
