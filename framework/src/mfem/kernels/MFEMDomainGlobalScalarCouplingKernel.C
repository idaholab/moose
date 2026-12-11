//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMDomainGlobalScalarCouplingKernel.h"
#include "MFEMProblem.h"

registerMooseObject("MooseApp", MFEMDomainGlobalScalarCouplingKernel);
registerMooseObjectAliased("MooseApp",
                           MFEMDomainGlobalScalarCouplingKernel,
                           "MFEMDomainScalarCouplingKernel");

InputParameters
MFEMDomainGlobalScalarCouplingKernel::validParams()
{
  InputParameters params = MFEMGlobalScalarCouplingKernel::validParams();
  params.addClassDescription(
      "Couples a scalar-valued MFEM field variable and an MFEM global scalar variable, adding "
      "$s\\,(f, v)_\\Omega$ to the equation of the field variable when the global scalar variable "
      "$s$ is the trial variable, or $(f, u)_\\Omega$ to the equation of the global scalar "
      "variable when the field variable $u$ is the trial variable.");
  params.addParam<MFEMScalarCoefficientName>(
      "coefficient", "1.", "Name of scalar coefficient $f$.");
  return params;
}

MFEMDomainGlobalScalarCouplingKernel::MFEMDomainGlobalScalarCouplingKernel(
    const InputParameters & parameters)
  : MFEMGlobalScalarCouplingKernel(parameters), _coef(getScalarCoefficient("coefficient"))
{
}

mfem::LinearFormIntegrator *
MFEMDomainGlobalScalarCouplingKernel::createCouplingLFIntegrator()
{
  return new mfem::DomainLFIntegrator(_coef);
}

#endif
