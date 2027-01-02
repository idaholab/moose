//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ADTimeKernelValue.h"

/**
 * The time derivative of the smoothed sign of a level set, (S(u) - S(u_old)) / dt, of the
 * monolithic conservative level set method of Quezada de Luna et al. (2019).
 */
class LevelSetSignTimeDerivative : public ADTimeKernelValue
{
public:
  static InputParameters validParams();

  LevelSetSignTimeDerivative(const InputParameters & parameters);

  virtual void initialSetup() override;

protected:
  virtual ADReal precomputeQpResidual() override;

  /// The half width of the interface
  const Real _epsilon;

  /// The level set at the previous time
  const VariableValue & _u_old;
};
