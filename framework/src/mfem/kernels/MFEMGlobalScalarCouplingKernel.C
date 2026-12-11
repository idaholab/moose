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
      "$l$ of the kernel in the 'LinearForm' sub-block, adding $s\\,l(v)$ to the left hand side of "
      "the equation of the field variable when the global scalar variable $s$ is the trial "
      "variable, or $l(u)$ to the left hand side of the equation of the global scalar variable "
      "when the field variable $u$ is the trial variable.");
  return params;
}

MFEMGlobalScalarCouplingKernel::MFEMGlobalScalarCouplingKernel(const InputParameters & parameters)
  : MFEMGlobalScalarCoupling(parameters), MFEMKernel(parameters, getFieldVariableName())
{
}

void
MFEMGlobalScalarCouplingKernel::setLinearForm(std::shared_ptr<MFEMKernel> linear_form)
{
  checkLinearForm(*linear_form);
  _linear_form = std::move(linear_form);
}

void
MFEMGlobalScalarCouplingKernel::addCouplingIntegrator(mfem::ParLinearForm & lf)
{
  if (!_linear_form)
    mooseError("A 'LinearForm' sub-block is required, holding the kernel whose linear form couples "
               "the variables.");
  if (isSubdomainRestricted())
    lf.AddDomainIntegrator(_linear_form->createLFIntegrator(), getSubdomainMarkers());
  else
    lf.AddDomainIntegrator(_linear_form->createLFIntegrator());
}

const VariableName &
MFEMGlobalScalarCouplingKernel::getTrialVariableName() const
{
  return isGlobalScalarTest() ? getFieldVariableName() : getGlobalScalarVariableName();
}

#endif
