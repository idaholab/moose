//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMEssentialBC.h"

InputParameters
MFEMEssentialBC::validParams()
{
  InputParameters params = MFEMBoundaryCondition::validParams();
  return params;
}

MFEMEssentialBC::MFEMEssentialBC(const InputParameters & parameters)
  : MFEMBoundaryCondition(parameters)
{
}

mfem::Array<int>
MFEMEssentialBC::getBoundaryTDofs(const mfem::FiniteElementSpace & fes, int component)
{
  mfem::Array<int> boundary_tdofs;
  fes.GetEssentialTrueDofs(getBoundaryMarkers(), boundary_tdofs, component);
  return boundary_tdofs;
}

#endif
