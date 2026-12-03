//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ADKernelGrad.h"

/**
 * The advection of the smoothed sign of a level set, in the conservative weak form
 * -(grad psi, v S(u)), of the monolithic conservative level set method of Quezada de Luna et al.
 * (2019).
 */
class LevelSetSignAdvection : public ADKernelGrad
{
public:
  static InputParameters validParams();

  LevelSetSignAdvection(const InputParameters & parameters);

protected:
  virtual ADRealVectorValue precomputeQpResidual() override;

  /// The half width of the interface
  const Real _epsilon;

  /// The velocity, a vector variable or a vector functor
  const Moose::Functor<ADRealVectorValue> & _velocity;
};
