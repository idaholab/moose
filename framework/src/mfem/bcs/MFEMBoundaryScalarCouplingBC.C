//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMBoundaryScalarCouplingBC.h"
#include "MFEMProblem.h"

registerMooseObject("MooseApp", MFEMBoundaryScalarCouplingBC);

InputParameters
MFEMBoundaryScalarCouplingBC::validParams()
{
  InputParameters params = MFEMScalarCouplingBC::validParams();
  params.addClassDescription(
      "Couples a scalar-valued MFEM field variable and an MFEM scalar variable on a boundary, "
      "adding $s\\,(f, v)_{\\partial\\Omega}$ to the equation of the field variable when the "
      "scalar variable $s$ is the trial variable, or $(f, u)_{\\partial\\Omega}$ to the "
      "equation of the scalar variable when the field variable $u$ is the trial variable.");
  params.addParam<MFEMScalarCoefficientName>(
      "coefficient", "1.", "Name of scalar coefficient $f$.");
  return params;
}

MFEMBoundaryScalarCouplingBC::MFEMBoundaryScalarCouplingBC(const InputParameters & parameters)
  : MFEMScalarCouplingBC(parameters), _coef(getScalarCoefficient("coefficient"))
{
}

mfem::LinearFormIntegrator *
MFEMBoundaryScalarCouplingBC::createCouplingLFIntegrator()
{
  return new mfem::BoundaryLFIntegrator(_coef);
}

#endif
