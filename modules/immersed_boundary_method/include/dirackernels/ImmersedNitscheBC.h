//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ImmersedSurfaceKernelBase.h"

/**
 * Weakly imposes u = g on an immersed surface with Nitsche's method, for an operator of the form
 * -div(k grad u). Adds the consistency term, the adjoint term (symmetric or nonsymmetric), and
 * the penalty term
 *
 *   -(k grad u . n, v) - s (k grad v . n, u - g) + (beta k / h)(u - g, v)
 *
 * where s = 1 for the symmetric and s = -1 for the nonsymmetric variant. For a tensor K,
 * the primal and adjoint conormals use K and its transpose, and the penalty uses n.K.n.
 */
class ImmersedNitscheBC : public ImmersedSurfaceKernelBase
{
public:
  static InputParameters validParams();

  ImmersedNitscheBC(const InputParameters & parameters);

protected:
  void initialSetup() override;
  ADReal computeQpResidual() override;

  /// Test function gradients
  const VariableTestGradient & _grad_test;

  /// Prescribed value g
  const Moose::Functor<ADReal> & _value;

  /// Diffusion coefficient k of the operator
  const Moose::Functor<ADReal> & _coef;

  /// Diffusion coefficient as a material property, if given
  const ADMaterialProperty<Real> * const _coef_prop;

  /// Constant tensor diffusivity, if given
  const RealTensorValue * const _tensor;
  /// Tensor diffusivity as an AD material property, if given
  const ADMaterialProperty<RealTensorValue> * const _tensor_prop;

  /// Penalty parameter beta
  const Real _penalty;

  /// Sign of the adjoint term: +1 symmetric, -1 nonsymmetric
  const Real _adjoint_sign;

  /// Weight jump 1 - epsilon across the surface for the consistency and adjoint fluxes; one
  /// without an active ImmersedIGA block
  Real _flux_scale = 1.0;

  /// Integrated coefficients of the test value and gradient at the current Dirac point
  ADReal _test_coefficient;
  ADRealVectorValue _grad_coefficient;
};
