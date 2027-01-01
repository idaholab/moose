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
 * Coriolis force in a momentum equation of the shallow water equations in a frame that rotates
 * with a constant angular velocity. The kernel acts on the momentum component given by its
 * variable. Only the part of the force tangent to the surface is applied, since the normal part
 * is balanced by the hydrostatic pressure.
 */
class SWEFVCoriolisSource : public FVElementalKernel
{
public:
  static InputParameters validParams();
  SWEFVCoriolisSource(const InputParameters & params);

protected:
  ADReal computeQpResidual() override;

  /// Momentum components hu, hv
  const Moose::Functor<ADReal> & _hu;
  const Moose::Functor<ADReal> & _hv;
  /// z-momentum, or nullptr on planar meshes
  const Moose::Functor<ADReal> * const _hw;
  /// Angular velocity vector of the rotating frame
  const RealVectorValue _omega;
  /// Cartesian component of the momentum that the kernel variable holds
  unsigned int _component;
};
