//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "FVElementalKernel.h"

/**
 * Manning bed friction in a momentum equation of the shallow water equations for the conserved
 * variables (h, hu, hv). The kernel acts on the momentum component given by its variable.
 */
class SWEFVFrictionSource : public FVElementalKernel
{
public:
  static InputParameters validParams();
  SWEFVFrictionSource(const InputParameters & params);

protected:
  ADReal computeQpResidual() override;

  /// Conserved variables h, hu, hv
  const Moose::Functor<ADReal> & _h;
  const Moose::Functor<ADReal> & _hu;
  const Moose::Functor<ADReal> & _hv;
  /// z-momentum, or nullptr on planar meshes
  const Moose::Functor<ADReal> * const _hw;
  /// Manning roughness coefficient n
  const Moose::Functor<ADReal> & _n;
  /// Gravitational acceleration
  const Moose::Functor<ADReal> & _g;
  /// Names of the x- and y-momentum variables, which identify the component the kernel acts on
  const MooseFunctorName _hu_name;
  const MooseFunctorName _hv_name;
  /// Water depth below which the velocity is desingularized
  const Real _dry_depth;
  /// Whether the decay rate of the momentum is limited to the inverse of the time step size
  const bool _limit_to_time_step;
};
