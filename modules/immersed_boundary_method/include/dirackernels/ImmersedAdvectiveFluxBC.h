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
 * Advective flux through an immersed surface, for advection written in conservative form
 * -(v u, grad w), which leaves the surface term (v . n u_b, w). Where the flow leaves the
 * physical domain, v . n > 0, u_b is the solution; where it enters, u_b is the inflow value.
 */
class ImmersedAdvectiveFluxBC : public ImmersedSurfaceKernelBase
{
public:
  static InputParameters validParams();

  ImmersedAdvectiveFluxBC(const InputParameters & parameters);

  void initialSetup() override;

protected:
  ADReal computeQpResidual() override;

  /// Advection velocity
  const Moose::Functor<ADRealVectorValue> & _velocity;

  /// Value of the advected quantity carried in where the flow enters
  const Moose::Functor<ADReal> & _inflow_value;

  /// Integrated upwind flux at the current Dirac point
  ADReal _flux;

  /// Weight jump 1 - epsilon across the surface; one without an active ImmersedIGA block
  Real _contrast = 1;
};
