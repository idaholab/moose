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
 * Cylindrical heat-conducting solid, as a native ActionComponent.
 *
 * Unlike classic THM's HeatStructureCylindrical (which integrates its own RZ-specific kernels,
 * since general axisymmetric coordinate axes did not yet exist in MOOSE), this uses MOOSE's native
 * COORD_RZ coordinate system with an arbitrarily-positioned/oriented axis, the same mechanism
 * framework/src/actioncomponents/CylinderComponent.C already demonstrates for a 2D RZ
 * ActionComponent - so the inherited HeatStructurePhysics needs no RZ-specific kernels at all.
 */
class HeatStructureCylindricalAC : public HeatStructure2DAC
{
public:
  static InputParameters validParams();
  HeatStructureCylindricalAC(const InputParameters & params);

  /// Inner radius of the heat structure
  Real innerRadius() const { return _inner_radius; }

  virtual Real getUnitPerimeter(ExteriorBoundaryType side) const override;
  virtual Real computeRadialBoundaryArea(Real length, Real y) const override;
  virtual Real computeAxialBoundaryArea(Real y_min, Real y_max) const override;

protected:
  virtual Real transverseOffset() const override { return _inner_radius; }
  virtual void setupComponent() override;

  /// Inner radius of the heat structure
  const Real _inner_radius;
};
