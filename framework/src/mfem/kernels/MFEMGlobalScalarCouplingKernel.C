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

registerMooseObject("MooseApp", MFEMGlobalScalarCouplingKernel);
registerMooseObjectAliased("MooseApp", MFEMGlobalScalarCouplingKernel, "MFEMScalarCouplingKernel");

InputParameters
MFEMGlobalScalarCouplingKernel::validParams()
{
  InputParameters params = MFEMKernel::validParams();
  params += MFEMGlobalScalarCoupling::validParams();
  params.addClassDescription(
      "Couples an MFEM field variable and an MFEM global scalar variable through the linear form "
      "$l$ of the kernel in the 'LinearForm' sub-block, adding $s\\,l(v)$ for a global scalar "
      "trial variable $s$, or $l(u)$ for a field trial variable $u$, to the left hand side of the "
      "equation of the test variable.");
  params.setDocString("variable",
                      "Test variable labelling the equation this kernel contributes to");
  return params;
}

MFEMGlobalScalarCouplingKernel::MFEMGlobalScalarCouplingKernel(const InputParameters & parameters)
  : MFEMKernel(parameters, getFieldVariableName(parameters)), MFEMGlobalScalarCoupling(parameters)
{
}

void
MFEMGlobalScalarCouplingKernel::addCouplingIntegrator(mfem::ParLinearForm & lf)
{
  if (isSubdomainRestricted())
    lf.AddDomainIntegrator(createCouplingIntegrator(), getSubdomainMarkers());
  else
    lf.AddDomainIntegrator(createCouplingIntegrator());
}

const VariableName &
MFEMGlobalScalarCouplingKernel::getTrialVariableName() const
{
  return isTestVariableGlobalScalar() ? getFieldVariableName() : getGlobalScalarVariableName();
}

#endif
