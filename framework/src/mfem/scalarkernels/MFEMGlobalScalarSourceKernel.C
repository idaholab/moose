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
  params.addRequiredParam<MFEMScalarCoefficientName>("coefficient",
                                                     "Name of scalar coefficient $f$.");
  // Set separately, as adding the parameter appends a list of functor types that includes those
  // that are not accepted
  params.setDocString(
      "coefficient",
      "Name of scalar coefficient $f$: a number, function or postprocessor, or a material "
      "property defined by one of these without block restriction. Functions are evaluated at the "
      "origin and, in transient problems, at the end of the timestep.");
  return params;
}

MFEMGlobalScalarSourceKernel::MFEMGlobalScalarSourceKernel(const InputParameters & parameters)
  : MFEMGlobalScalarKernel(parameters), _coef(getMeshIndependentCoefficient("coefficient"))
{
}

#endif
