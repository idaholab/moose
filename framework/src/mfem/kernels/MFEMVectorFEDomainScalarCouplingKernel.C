//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMVectorFEDomainScalarCouplingKernel.h"
#include "MFEMProblem.h"

registerMooseObject("MooseApp", MFEMVectorFEDomainScalarCouplingKernel);

InputParameters
MFEMVectorFEDomainScalarCouplingKernel::validParams()
{
  InputParameters params = MFEMScalarCouplingKernel::validParams();
  params.addClassDescription(
      "Couples an H(curl) or H(div) conforming MFEM field variable and an MFEM scalar variable, "
      "adding $s\\,(\\vec f, \\vec v)_\\Omega$ to the equation of the field variable when the "
      "scalar variable $s$ is the trial variable, or $(\\vec f, \\vec u)_\\Omega$ to the equation "
      "of the scalar variable when the field variable $\\vec u$ is the trial variable.");
  params.addParam<MFEMVectorCoefficientName>(
      "vector_coefficient", "1. 1. 1.", "Name of vector coefficient $\\vec f$.");
  return params;
}

MFEMVectorFEDomainScalarCouplingKernel::MFEMVectorFEDomainScalarCouplingKernel(
    const InputParameters & parameters)
  : MFEMScalarCouplingKernel(parameters), _vec_coef(getVectorCoefficient("vector_coefficient"))
{
}

mfem::LinearFormIntegrator *
MFEMVectorFEDomainScalarCouplingKernel::createCouplingLFIntegrator()
{
  return new mfem::VectorFEDomainLFIntegrator(_vec_coef);
}

#endif
