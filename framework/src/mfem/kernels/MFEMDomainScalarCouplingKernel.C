//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMDomainScalarCouplingKernel.h"
#include "MFEMProblem.h"

registerMooseObject("MooseApp", MFEMDomainScalarCouplingKernel);

InputParameters
MFEMDomainScalarCouplingKernel::validParams()
{
  InputParameters params = MFEMScalarCouplingKernel::validParams();
  params.addClassDescription(
      "Couples a scalar-valued MFEM field variable and an MFEM scalar variable, adding "
      "$s\\,(f, v)_\\Omega$ to the equation of the field variable when the scalar variable $s$ is "
      "the trial variable, or $(f, u)_\\Omega$ to the equation of the scalar variable when the "
      "field variable $u$ is the trial variable.");
  params.addParam<MFEMScalarCoefficientName>(
      "coefficient", "1.", "Name of scalar coefficient $f$.");
  return params;
}

MFEMDomainScalarCouplingKernel::MFEMDomainScalarCouplingKernel(const InputParameters & parameters)
  : MFEMScalarCouplingKernel(parameters), _coef(getScalarCoefficient("coefficient"))
{
}

mfem::LinearFormIntegrator *
MFEMDomainScalarCouplingKernel::createCouplingLFIntegrator()
{
  return new mfem::DomainLFIntegrator(_coef);
}

#endif
