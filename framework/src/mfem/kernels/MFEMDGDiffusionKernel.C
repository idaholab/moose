//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMDGDiffusionKernel.h"
#include "MFEMProblem.h"

registerMooseObject("MooseApp", MFEMDGDiffusionKernel);

InputParameters
MFEMDGDiffusionKernel::validParams()
{
  InputParameters params = MFEMKernel::validParams();
  params.addClassDescription("Adds the face integrator for DG diffusion");
  params.addParam<MFEMScalarCoefficientName>("coefficient",
                                             "1.0",
                                             "Name of property for diffusion coefficient k. "
                                             "Mutually exclusive with 'matrix_coefficient'.");
  params.addParam<MFEMMatrixCoefficientName>(
      "matrix_coefficient",
      "Name of matrix coefficient for property k. Mutually exclusive with 'coefficient'.");
  params.addParam<mfem::real_t>("sigma", -1.0, "Symmetry parameter. Typically +/- 1.0");
  params.addParam<mfem::real_t>(
      "kappa", "Penalty parameter. Should be non-negative. Will default to (order+1)^2");
  return params;
}

MFEMDGDiffusionKernel::MFEMDGDiffusionKernel(const InputParameters & parameters)
  : MFEMKernel(parameters),
    _fe_order(getMFEMProblem().getGridFunction(_test_var_name)->ParFESpace()->FEColl()->GetOrder()),
    _coef(nullptr),
    _matrix_coef(nullptr),
    _sigma(getParam<mfem::real_t>("sigma")),
    _kappa((isParamSetByUser("kappa")) ? getParam<mfem::real_t>("kappa")
                                       : (_fe_order + 1) * (_fe_order + 1))
{
  if (isParamSetByUser("coefficient") && isParamSetByUser("matrix_coefficient"))
    paramError("coefficient", "Specify only one of 'coefficient' and 'matrix_coefficient'.");

  if (isParamValid("matrix_coefficient"))
    _matrix_coef = &getMatrixCoefficient("matrix_coefficient");
  else
    _coef = &getScalarCoefficient("coefficient");
}

mfem::BilinearFormIntegrator *
MFEMDGDiffusionKernel::createBFIntegrator()
{
  if (_matrix_coef)
    return new mfem::DGDiffusionIntegrator(*_matrix_coef, _sigma, _kappa);
  else
    return new mfem::DGDiffusionIntegrator(*_coef, _sigma, _kappa);
}

#endif
