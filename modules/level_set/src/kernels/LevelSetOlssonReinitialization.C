//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

// MOOSE includes
#include "LevelSetOlssonReinitialization.h"

registerMooseObject("LevelSetApp", LevelSetOlssonReinitialization);

InputParameters
LevelSetOlssonReinitialization::validParams()
{
  InputParameters params = ADKernelGrad::validParams();
  params.addClassDescription(
      "The conservative re-initialization equation defined by Olsson et. al. (2005, 2007).");
  params.addRequiredCoupledVar(
      "phi_0",
      "The level set variable at the start of the re-initialization, from which the normal is "
      "computed.");
  params.addCoupledVar("normal",
                       "A vector variable holding the interface normal, used in place of the "
                       "normal computed from phi_0 at each quadrature point.");
  params.addParam<bool>(
      "use_modified_reinitilization_formulation",
      false,
      "Use the modified reinitilization formulation (Olsson et. al. (2007), section 2.2.1).");
  params.addRequiredParam<PostprocessorName>(
      "epsilon", "The epsilon coefficient to be used in the reinitialization calculation.");
  return params;
}

LevelSetOlssonReinitialization::LevelSetOlssonReinitialization(const InputParameters & parameters)
  : ADKernelGrad(parameters),
    _grad_levelset_0(adCoupledGradient("phi_0")),
    _normal(isCoupled("normal") ? &adCoupledVectorValue("normal") : nullptr),
    _epsilon(getPostprocessorValue("epsilon")),
    _use_modified_reinitilization_formulation(
        getParam<bool>("use_modified_reinitilization_formulation"))
{
}

ADRealVectorValue
LevelSetOlssonReinitialization::precomputeQpResidual()
{
  ADRealVectorValue n_hat;
  if (_normal)
    n_hat = (*_normal)[_qp];
  else
    n_hat = _grad_levelset_0[_qp] /
            (_grad_levelset_0[_qp].norm() + std::numeric_limits<Real>::epsilon());
  ADRealVectorValue f = _u[_qp] * (1 - _u[_qp]) * n_hat;
  if (_use_modified_reinitilization_formulation)
    return (-f + _epsilon * (_grad_u[_qp] * n_hat) * n_hat);
  else
    return (-f + _epsilon * _grad_u[_qp]);
}
