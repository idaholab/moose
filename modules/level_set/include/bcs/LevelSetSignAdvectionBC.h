//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ADIntegratedBC.h"

/**
 * The boundary flux (psi_i, S(u) v.n) of LevelSetSignAdvection on boundaries the flow crosses.
 */
class LevelSetSignAdvectionBC : public ADIntegratedBC
{
public:
  static InputParameters validParams();

  LevelSetSignAdvectionBC(const InputParameters & parameters);

protected:
  virtual ADReal computeQpResidual() override;

  /// The half width of the interface
  const Real _epsilon;

  /// The velocity, a vector variable or a vector functor
  const Moose::Functor<ADRealVectorValue> & _velocity;
};
