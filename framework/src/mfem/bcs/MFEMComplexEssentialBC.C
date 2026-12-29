//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMComplexEssentialBC.h"

InputParameters
MFEMComplexEssentialBC::validParams()
{
  InputParameters params = MFEMBoundaryCondition::validParams();
  return params;
}

MFEMComplexEssentialBC::MFEMComplexEssentialBC(const InputParameters & parameters)
  : MFEMBoundaryCondition(parameters)
{
}

mfem::Array<int>
MFEMComplexEssentialBC::getBoundaryTDofs(const mfem::ParFiniteElementSpace & pfes, int component)
{
  mfem::Array<int> boundary_tdofs;
  pfes.GetEssentialTrueDofs(getBoundaryMarkers(), boundary_tdofs, component);
  return boundary_tdofs;
}

#endif
