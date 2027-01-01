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
 * Tide-generating force of the Sun and the Moon in a momentum equation of the shallow water
 * equations on a sphere that is centered at the origin and fixed to the rotating Earth. The
 * kernel acts on the momentum component given by its variable and applies the part of the force
 * tangent to the surface; the normal part only changes the gravitational acceleration by a
 * relative amount of about 1e-7. The positions of the Sun and the Moon follow from the absolute
 * time, which is the simulation time added to a start date.
 */
class SWEFVTidalForce : public FVElementalKernel
{
public:
  static InputParameters validParams();
  SWEFVTidalForce(const InputParameters & params);

  void initialSetup() override;
  void timestepSetup() override;

protected:
  ADReal computeQpResidual() override;

  /// Water depth
  const Moose::Functor<ADReal> & _h;
  /// Cartesian component of the momentum that the kernel variable holds
  unsigned int _component;

  /// Time in seconds since 1970-01-01 00:00:00 UTC at the simulation time zero
  Real _start_epoch;
  /// Length of the unit of the simulation time in seconds
  const Real _seconds_per_time_unit;

  /// Factor on the force that accounts for the tide of the solid Earth
  const Real _body_tide_factor;

  /// Gravitational parameters G M of Sun and Moon
  const Real _mu_sun;
  const Real _mu_moon;
  /// Mean distances of Sun and Moon from the Earth
  const Real _sun_distance;
  const Real _moon_distance;
  /// Whether the distance of the Sun follows the eccentric orbit of the Earth
  const bool _seasonal_sun_distance;

  /// Unit vectors toward Sun and Moon in the Earth-fixed frame at the current time
  RealVectorValue _sun_direction;
  RealVectorValue _moon_direction;
  /// Distance of the Sun at the current time
  Real _current_sun_distance;
};
