//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ADTimeKernelGrad.h"

/**
 * The penalty (grad psi, lambda (grad u - q)), with q the lagged projected normal, that drives a
 * level set toward a signed distance (Quezada de Luna et al., 2019). It is backward Euler under
 * both implicit Euler and Crank-Nicolson.
 */
class LevelSetDistancePenalty : public ADTimeKernelGrad
{
public:
  static InputParameters validParams();

  LevelSetDistancePenalty(const InputParameters & parameters);

  virtual void initialSetup() override;

protected:
  virtual ADRealVectorValue precomputeQpResidual() override;

  /// The penalty coefficient, a velocity
  const Real _lambda;

  /// The projected normal
  const VectorVariableValue & _normal;
};
