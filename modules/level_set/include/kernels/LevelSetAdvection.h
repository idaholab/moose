//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ADKernelValue.h"

/**
 * Advection Kernel for the levelset equation.
 *
 * \psi_i \vec{v} \nabla u,
 * where \vec{v} is the interface velocity that is a set of
 * coupled variables, or \psi_i \nabla \cdot (\vec{v} u) in conservative form.
 */
class LevelSetAdvection : public ADKernelValue
{
public:
  static InputParameters validParams();

  LevelSetAdvection(const InputParameters & parameters);

protected:
  virtual ADReal precomputeQpResidual() override;

  /// Velocity vector variable
  const ADVectorVariableValue & _velocity;

  /// Velocity gradient, coupled only in conservative form for the divergence
  const ADVectorVariableGradient * const _grad_velocity;
};
