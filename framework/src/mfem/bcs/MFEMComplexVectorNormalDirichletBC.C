//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMComplexVectorNormalDirichletBC.h"

registerMooseObject("MooseApp", MFEMComplexVectorNormalDirichletBC);

InputParameters
MFEMComplexVectorNormalDirichletBC::validParams()
{
  InputParameters params = MFEMComplexVectorDirichletBCBase::validParams();
  params.addClassDescription(
      "Applies a complex Dirichlet condition to the normal components of a vector variable.");
  return params;
}

MFEMComplexVectorNormalDirichletBC::MFEMComplexVectorNormalDirichletBC(
    const InputParameters & parameters)
  : MFEMComplexVectorDirichletBCBase(parameters)
{
}

void
MFEMComplexVectorNormalDirichletBC::ApplyBC(mfem::ParComplexGridFunction & gridfunc,
                                            mfem::Array<int> & ess_tdofs)
{
  gridfunc.ProjectBdrCoefficientNormal(_vec_coef_real, _vec_coef_imag, getBoundaryMarkers());
  ess_tdofs.Append(getBoundaryTDofs(*gridfunc.ParFESpace()));
}

#endif
