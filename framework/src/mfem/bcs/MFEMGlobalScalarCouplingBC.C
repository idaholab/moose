//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMGlobalScalarCouplingBC.h"
#include "MFEMProblem.h"

registerMooseObject("MooseApp", MFEMGlobalScalarCouplingBC);
registerMooseObjectAliased("MooseApp", MFEMGlobalScalarCouplingBC, "MFEMScalarCouplingBC");

InputParameters
MFEMGlobalScalarCouplingBC::validParams()
{
  InputParameters params = MFEMBoundaryCondition::validParams();
  params += MFEMGlobalScalarCoupling::validParams();
  params.addClassDescription(
      "Couples an MFEM field variable and an MFEM global scalar variable through the linear form "
      "$l$ of the integrated boundary condition in the 'LinearForm' sub-block, adding "
      "$s\\,l(v)$ to the left hand side of the equation of the field variable when the global "
      "scalar variable $s$ is the trial variable, or $l(u)$ to the left hand side of the equation "
      "of the global scalar variable when the field variable $u$ is the trial variable.");
  return params;
}

MFEMGlobalScalarCouplingBC::MFEMGlobalScalarCouplingBC(const InputParameters & parameters)
  : MFEMGlobalScalarCoupling(parameters), MFEMBoundaryCondition(parameters, getFieldVariableName())
{
}

void
MFEMGlobalScalarCouplingBC::setLinearForm(std::shared_ptr<MFEMIntegratedBC> linear_form)
{
  checkLinearForm(*linear_form);
  _linear_form = std::move(linear_form);
}

void
MFEMGlobalScalarCouplingBC::addCouplingIntegrator(mfem::ParLinearForm & lf)
{
  if (!_linear_form)
    mooseError("A 'LinearForm' sub-block is required, holding the integrated boundary condition "
               "whose linear form couples the variables.");
  if (isBoundaryRestricted())
    lf.AddBoundaryIntegrator(_linear_form->createLFIntegrator(), getBoundaryMarkers());
  else
    lf.AddBoundaryIntegrator(_linear_form->createLFIntegrator());
}

#endif
