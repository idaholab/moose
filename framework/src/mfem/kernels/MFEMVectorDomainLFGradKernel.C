//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMVectorDomainLFGradKernel.h"
#include "MFEMFlattenedMatrixCoefficient.h"
#include "MFEMProblem.h"

registerMooseObject("MooseApp", MFEMVectorDomainLFGradKernel);

InputParameters
MFEMVectorDomainLFGradKernel::validParams()
{
  InputParameters params = MFEMKernel::validParams();
  params.addClassDescription(
      "Adds the domain integrator to an MFEM problem for the linear form "
      "$(F, \\vec \\nabla \\vec v)_\\Omega$, where $\\vec v$ is an H1 vector test function and "
      "$F$ is a matrix coefficient. If only a scalar coefficient $f$ is provided, $F = f I$, "
      "giving the linear form $(f, \\vec \\nabla \\cdot \\vec v)_\\Omega$.");
  params.addParam<MFEMScalarCoefficientName>(
      "coefficient",
      "1.",
      "Name of the scalar coefficient f defining the isotropic tensor F = f I. Cannot be set "
      "together with 'matrix_coefficient'.");
  params.addParam<MFEMMatrixCoefficientName>(
      "matrix_coefficient",
      "Name of the matrix coefficient F, whose entry (i, j) multiplies the derivative of "
      "component i of the test function in direction j.");
  return params;
}

MFEMVectorDomainLFGradKernel::MFEMVectorDomainLFGradKernel(const InputParameters & parameters)
  : MFEMKernel(parameters), _flattened_tensor_coef(declareFlattenedTensorCoefficient())
{
}

mfem::VectorCoefficient &
MFEMVectorDomainLFGradKernel::declareFlattenedTensorCoefficient()
{
  // mfem::VectorDomainLFGradIntegrator sizes the element vector from the shape of F alone, and
  // MFEM does not check that size against the test space during assembly.
  const auto & fespace = getMFEMProblem().getMFEMVariableFESpace(_test_var_name);
  const int sdim = fespace.GetParMesh()->SpaceDimension();
  // GetVectorDim() exceeds GetVDim() for vector-valued basis functions, such as Nedelec elements.
  if (fespace.GetVDim() != sdim || fespace.GetVectorDim() != sdim)
    paramError("variable",
               "must be a vector variable with one component per spatial dimension (",
               sdim,
               "), each in a scalar finite element space such as H1.");

  auto & coefficients = getMFEMProblem().getCoefficients();
  const auto prefix =
      "__VectorDomainLFGradKernel_" + parameters().get<std::string>(MooseBase::unique_name_param);

  if (isParamValid("matrix_coefficient"))
  {
    if (isParamSetByUser("coefficient"))
      paramError("coefficient",
                 "Only one of 'coefficient' and 'matrix_coefficient' may be set by the user.");
    auto & tensor = getMatrixCoefficient("matrix_coefficient");
    if (tensor.GetHeight() != sdim || tensor.GetWidth() != sdim)
      paramError("matrix_coefficient",
                 "must be a ",
                 sdim,
                 " x ",
                 sdim,
                 " matrix to match the spatial dimension, but is ",
                 tensor.GetHeight(),
                 " x ",
                 tensor.GetWidth(),
                 ".");
    return coefficients.declareVector<MFEMFlattenedMatrixCoefficient>(prefix, tensor);
  }

  auto & isotropic_tensor = coefficients.declareMatrix<mfem::ScalarMatrixProductCoefficient>(
      prefix + "_isotropic",
      getScalarCoefficient("coefficient"),
      coefficients.declareMatrix<mfem::IdentityMatrixCoefficient>(prefix + "_identity", sdim));
  return coefficients.declareVector<MFEMFlattenedMatrixCoefficient>(prefix, isotropic_tensor);
}

mfem::LinearFormIntegrator *
MFEMVectorDomainLFGradKernel::createLFIntegrator()
{
  return new mfem::VectorDomainLFGradIntegrator(_flattened_tensor_coef);
}

#endif
