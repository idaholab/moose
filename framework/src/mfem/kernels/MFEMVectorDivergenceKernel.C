//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMVectorDivergenceKernel.h"
#include "MFEMProblem.h"

registerMooseObject("MooseApp", MFEMVectorDivergenceKernel);

InputParameters
MFEMVectorDivergenceKernel::validParams()
{
  InputParameters params = MFEMMixedBilinearFormKernel::validParams();
  params.addClassDescription(
      "Adds the domain integrator to an MFEM problem for the mixed bilinear form "
      "$(k \\vec \\nabla \\cdot \\vec u, v)_\\Omega$ arising from the weak form "
      "of the divergence operator $k \\vec \\nabla \\cdot \\vec u$, where $\\vec u$ is an H1 "
      "vector variable and $v$ is a scalar test function.");
  params.addParam<MFEMScalarCoefficientName>("coefficient", "1.", "Name of property k to use.");
  // mfem::VectorDivergenceIntegrator only implements the mixed form, so the trial variable can
  // never default to the test variable.
  params.makeParamRequired<VariableName>("trial_variable");
  params.setDocString("trial_variable",
                      "The vector variable u, or the scalar variable if 'transpose' is true.");
  return params;
}

MFEMVectorDivergenceKernel::MFEMVectorDivergenceKernel(const InputParameters & parameters)
  : MFEMMixedBilinearFormKernel(parameters), _coef(getScalarCoefficient("coefficient"))
{
  // mfem::VectorDivergenceIntegrator sizes the element matrix from the trial vector components
  // and the scalar test functions, and MFEM does not check those sizes against the FE spaces
  // during assembly. The transpose swaps the roles of the two variables.
  const std::string vector_param = _transpose ? "variable" : "trial_variable";
  const std::string scalar_param = _transpose ? "trial_variable" : "variable";
  auto & problem = getMFEMProblem();
  const auto & vector_fespace =
      problem.getMFEMVariableFESpace(getParam<VariableName>(vector_param));
  const auto & scalar_fespace =
      problem.getMFEMVariableFESpace(getParam<VariableName>(scalar_param));
  const int sdim = vector_fespace.GetParMesh()->SpaceDimension();
  // GetVectorDim() exceeds GetVDim() for vector-valued basis functions, such as Nedelec elements.
  if (vector_fespace.GetVDim() != sdim || vector_fespace.GetVectorDim() != sdim)
    paramError(vector_param,
               "must be a vector variable with one component per spatial dimension (",
               sdim,
               "), each in a scalar finite element space such as H1",
               _transpose ? ", since 'transpose' is true." : ".");
  if (scalar_fespace.GetVectorDim() != 1)
    paramError(scalar_param,
               "must be a scalar variable",
               _transpose ? ", since 'transpose' is true." : ".");
}

mfem::BilinearFormIntegrator *
MFEMVectorDivergenceKernel::createMBFIntegrator()
{
  return new mfem::VectorDivergenceIntegrator(_coef);
}

#endif
