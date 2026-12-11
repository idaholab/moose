//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMVectorFEBoundaryFluxGlobalScalarCouplingBC.h"
#include "MFEMProblem.h"

registerMooseObject("MooseApp", MFEMVectorFEBoundaryFluxGlobalScalarCouplingBC);
registerMooseObjectAliased("MooseApp",
                           MFEMVectorFEBoundaryFluxGlobalScalarCouplingBC,
                           "MFEMVectorFEBoundaryFluxScalarCouplingBC");

InputParameters
MFEMVectorFEBoundaryFluxGlobalScalarCouplingBC::validParams()
{
  InputParameters params = MFEMGlobalScalarCouplingBC::validParams();
  params.addClassDescription(
      "Couples an H(div) conforming MFEM field variable and an MFEM global scalar variable through "
      "its normal component on a boundary, adding $s\\,(f, \\vec v \\cdot \\hat "
      "n)_{\\partial\\Omega}$ to the equation of the field variable when the global scalar "
      "variable $s$ is the trial variable, or $(f, \\vec u \\cdot \\hat n)_{\\partial\\Omega}$ to "
      "the equation of the global scalar variable when the field variable $\\vec u$ is the trial "
      "variable.");
  params.addParam<MFEMScalarCoefficientName>(
      "coefficient", "1.", "Name of scalar coefficient $f$.");
  return params;
}

MFEMVectorFEBoundaryFluxGlobalScalarCouplingBC::MFEMVectorFEBoundaryFluxGlobalScalarCouplingBC(
    const InputParameters & parameters)
  : MFEMGlobalScalarCouplingBC(parameters), _coef(getScalarCoefficient("coefficient"))
{
}

mfem::LinearFormIntegrator *
MFEMVectorFEBoundaryFluxGlobalScalarCouplingBC::createCouplingLFIntegrator()
{
  return new mfem::VectorFEBoundaryFluxLFIntegrator(_coef);
}

#endif
