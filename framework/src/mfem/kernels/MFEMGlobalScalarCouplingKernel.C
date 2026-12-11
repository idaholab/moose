//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMGlobalScalarCouplingKernel.h"
#include "MFEMProblem.h"

InputParameters
MFEMGlobalScalarCouplingKernel::validParams()
{
  InputParameters params = MFEMKernel::validParams();
  params += MFEMGlobalScalarCoupling::validParams();
  params.addClassDescription(
      "Base class for kernels coupling an MFEM field variable and an MFEM global scalar variable.");
  return params;
}

MFEMGlobalScalarCouplingKernel::MFEMGlobalScalarCouplingKernel(const InputParameters & parameters)
  : MFEMGlobalScalarCoupling(parameters), MFEMKernel(parameters, getFieldVariableName())
{
}

void
MFEMGlobalScalarCouplingKernel::addCouplingIntegrator(mfem::ParLinearForm & lf)
{
  if (isSubdomainRestricted())
    lf.AddDomainIntegrator(createCouplingLFIntegrator(), getSubdomainMarkers());
  else
    lf.AddDomainIntegrator(createCouplingLFIntegrator());
}

const VariableName &
MFEMGlobalScalarCouplingKernel::getTrialVariableName() const
{
  return isGlobalScalarTest() ? getFieldVariableName() : getGlobalScalarVariableName();
}

#endif
