//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMVectorComponentDirichletBC.h"

registerMooseObject("MooseApp", MFEMVectorComponentDirichletBC);

InputParameters
MFEMVectorComponentDirichletBC::validParams()
{
  InputParameters params = MFEMEssentialBC::validParams();
  params.addClassDescription(
      "Applies a Dirichlet condition to a single component of a vector variable.");
  params.addRequiredParam<MFEMScalarCoefficientName>(
      "coefficient", "The coefficient setting the values on the essential boundary");
  params.addRequiredParam<unsigned int>("component",
                                        "Vector component constrained by this BC (0-indexed).");
  return params;
}

MFEMVectorComponentDirichletBC::MFEMVectorComponentDirichletBC(const InputParameters & parameters)
  : MFEMEssentialBC(parameters),
    _coef(getScalarCoefficient("coefficient")),
    _component(getParam<unsigned int>("component"))
{
}

void
MFEMVectorComponentDirichletBC::ApplyBC(mfem::GridFunction & gridfunc)
{
  const int vdim = gridfunc.FESpace()->GetVDim();
  if (static_cast<int>(_component) >= vdim)
    paramError("component", "must be smaller than the number of components of the variable.");

  mfem::Array<mfem::Coefficient *> coefs(vdim);
  coefs = nullptr;
  coefs[_component] = &_coef;
  gridfunc.ProjectBdrCoefficient(coefs.GetData(), getBoundaryMarkers());
}

#endif
