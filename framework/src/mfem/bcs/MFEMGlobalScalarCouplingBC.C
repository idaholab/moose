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

InputParameters
MFEMGlobalScalarCouplingBC::validParams()
{
  InputParameters params = MFEMBoundaryCondition::validParams();
  params += MFEMGlobalScalarCoupling::validParams();
  params.addClassDescription("Base class for boundary conditions coupling an MFEM field variable "
                             "and an MFEM global scalar variable.");
  return params;
}

MFEMGlobalScalarCouplingBC::MFEMGlobalScalarCouplingBC(const InputParameters & parameters)
  : MFEMGlobalScalarCoupling(parameters), MFEMBoundaryCondition(parameters, getFieldVariableName())
{
}

void
MFEMGlobalScalarCouplingBC::addCouplingIntegrator(mfem::ParLinearForm & lf)
{
  if (isBoundaryRestricted())
    lf.AddBoundaryIntegrator(createCouplingLFIntegrator(), getBoundaryMarkers());
  else
    lf.AddBoundaryIntegrator(createCouplingLFIntegrator());
}

#endif
