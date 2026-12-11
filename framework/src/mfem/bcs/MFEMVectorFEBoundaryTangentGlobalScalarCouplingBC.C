//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMVectorFEBoundaryTangentGlobalScalarCouplingBC.h"
#include "MFEMProblem.h"

registerMooseObject("MooseApp", MFEMVectorFEBoundaryTangentGlobalScalarCouplingBC);
registerMooseObjectAliased("MooseApp",
                           MFEMVectorFEBoundaryTangentGlobalScalarCouplingBC,
                           "MFEMVectorFEBoundaryTangentScalarCouplingBC");

InputParameters
MFEMVectorFEBoundaryTangentGlobalScalarCouplingBC::validParams()
{
  InputParameters params = MFEMGlobalScalarCouplingBC::validParams();
  params.addClassDescription(
      "Couples an H(curl) conforming MFEM field variable in 3D and an MFEM global scalar variable "
      "through its tangential component on a boundary, adding $s\\,(\\hat n \\times \\vec f, \\vec "
      "v)_{\\partial\\Omega}$ to the equation of the field variable when the global scalar "
      "variable $s$ is the trial variable, or $(\\hat n \\times \\vec f, \\vec "
      "u)_{\\partial\\Omega}$ to the equation of the global scalar variable when the field "
      "variable $\\vec u$ is the trial variable.");
  params.addParam<MFEMVectorCoefficientName>(
      "vector_coefficient", "1. 1. 1.", "Name of vector coefficient $\\vec f$.");
  return params;
}

MFEMVectorFEBoundaryTangentGlobalScalarCouplingBC::
    MFEMVectorFEBoundaryTangentGlobalScalarCouplingBC(const InputParameters & parameters)
  : MFEMGlobalScalarCouplingBC(parameters), _vec_coef(getVectorCoefficient("vector_coefficient"))
{
}

mfem::LinearFormIntegrator *
MFEMVectorFEBoundaryTangentGlobalScalarCouplingBC::createCouplingLFIntegrator()
{
  return new mfem::VectorFEBoundaryTangentLFIntegrator(_vec_coef);
}

#endif
