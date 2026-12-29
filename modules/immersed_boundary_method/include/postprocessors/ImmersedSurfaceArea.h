//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "GeneralPostprocessor.h"

class ImmersedSurfaceQuadrature;

/**
 * Reports the integrated surface measure, including the coordinate factor for a revolved mesh.
 */
class ImmersedSurfaceArea : public GeneralPostprocessor
{
public:
  static InputParameters validParams();

  ImmersedSurfaceArea(const InputParameters & parameters);

  void initialize() override {}
  void execute() override {}
  Real getValue() const override;

private:
  /// Surface quadrature whose measure is reported
  const ImmersedSurfaceQuadrature & _surface;
};
