//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ADVectorDGKernel.h"

/**
 * Symmetric interior penalty DG kernel for the diffusion of a vector variable, the vector
 * analogue of ADDGDiffusion (applied to each component):
 *
 * \f$ -\{ D \nabla u \cdot n \} \cdot [v] + \epsilon [u] \cdot \{ D \nabla v \cdot n \}
 *     + \sigma / h [u] \cdot [v] \f$
 *
 * It requests the gradients of the solution and of the test functions, which ADVectorDGKernel
 * does not provide by default.
 */
class ADVectorDGDiffusion : public ADVectorDGKernel
{
public:
  static InputParameters validParams();

  ADVectorDGDiffusion(const InputParameters & parameters);

protected:
  virtual ADReal computeQpResidual(Moose::DGResidualType type) override;
  virtual void initQpResidual(Moose::DGResidualType type) override;

  /// Gradients of the test functions on the element and neighbor sides
  const VectorVariableTestGradient & _grad_test;
  const VectorVariableTestGradient & _grad_test_neighbor;

  /// Gradients of the solution on the element and neighbor sides
  const ADVectorVariableGradient & _grad_u;
  const ADVectorVariableGradient & _grad_u_neighbor;

  const Real _epsilon;
  const Real _sigma;
  const ADMaterialProperty<Real> & _diff;
  const ADMaterialProperty<Real> & _diff_neighbor;

  Real _h_elem;
};
