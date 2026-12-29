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

/** Restore the interior pressure boundary term for integrated by parts momentum. */
class ImmersedINSPressureTraction : public ImmersedSurfaceKernelBase
{
public:
  static InputParameters validParams();
  ImmersedINSPressureTraction(const InputParameters & parameters);

  void initialSetup() override;

protected:
  ADReal computeQpResidual() override;

  /// Pressure
  const ADVariableValue & _pressure;
  /// Momentum component this traction acts on
  const unsigned int _component;
  /// Jump in the volume weight across the interface.
  Real _jump = 1;
};
