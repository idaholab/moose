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

class Function;

/**
 * Imposes a prescribed outward flux q on an immersed surface by adding -(q, v). The flux is given
 * either as a scalar q = k grad u . n, or as a flux vector F whose normal component F . n is taken
 * with the surface normal.
 */
class ImmersedFluxBC : public ImmersedSurfaceKernelBase
{
public:
  static InputParameters validParams();

  ImmersedFluxBC(const InputParameters & parameters);

  void initialSetup() override;

protected:
  ADReal computeQpResidual() override;

  /// Prescribed scalar outward flux, if given
  const Moose::Functor<ADReal> * const _flux;

  /// Prescribed flux vector, if given
  const Function * const _flux_vector;

  /// Prescribed flux at the current point
  ADReal _q;

  /// Weight jump 1 - epsilon across the surface; one without an active ImmersedIGA block
  Real _contrast = 1;
};
