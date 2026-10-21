//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "HeatStructure2DAC.h"

/**
 * Plate (Cartesian) heat-conducting solid, as a native ActionComponent.
 */
class HeatStructurePlateAC : public HeatStructure2DAC
{
public:
  static InputParameters validParams();
  HeatStructurePlateAC(const InputParameters & params);

  virtual Real getUnitPerimeter(ExteriorBoundaryType side) const override;
  virtual Real computeRadialBoundaryArea(Real length, Real y) const override;
  virtual Real computeAxialBoundaryArea(Real y_min, Real y_max) const override;

  /// Dimension of the plate in the third (depth) direction
  Real depth() const { return _depth; }

protected:
  virtual Real transverseOffset() const override { return 0; }

  /// Dimension of the plate in the third (depth) direction, which is the unit perimeter of its
  /// inner/outer sides (see getUnitPerimeter())
  const Real _depth;
};
