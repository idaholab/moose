//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SWEFVTidalForce.h"
#include "SWEAstronomy.h"
#include "SWEFluxUtils.h"
#include "Units.h"

registerMooseObject("ShallowWaterApp", SWEFVTidalForce);

InputParameters
SWEFVTidalForce::validParams()
{
  InputParameters params = FVElementalKernel::validParams();
  params.addClassDescription(
      "Tide-generating force of the Sun and the Moon in a momentum equation of the shallow water "
      "equations on a sphere. The kernel acts on the momentum component given by its variable.");
  params.addRequiredParam<MooseFunctorName>("h", "Water depth");
  params.addRequiredParam<MooseFunctorName>("hu", "x-momentum per unit area, h*u");
  params.addRequiredParam<MooseFunctorName>("hv", "y-momentum per unit area, h*v");
  params.addRequiredParam<MooseFunctorName>("hw", "z-momentum per unit area, h*w");
  params.addParam<Real>(
      "start_epoch", "Time in seconds since 1970-01-01 00:00:00 UTC at the simulation time zero");
  params.addParam<std::string>(
      "start_datetime",
      "Date and time at the simulation time zero as 'YYYY-MM-DD HH:MM' or 'YYYY-MM-DD HH:MM:SS'");
  params.addParam<Real>(
      "utc_offset", 0, "Offset of the time zone of 'start_datetime' from UTC in hours");
  params.addParam<std::string>(
      "time_unit",
      "s",
      "Unit of the simulation time, for example 's', 'min', 'h' or 'day'. The simulation time in "
      "this unit is added to the start date, and the acceleration is converted to this unit.");
  // IAU 2015 nominal solar mass parameter
  params.addParam<Real>("mu_sun", 1.3271244e20, "Gravitational parameter G M of the Sun [m^3/s^2]");
  // lunar mass parameter of the JPL DE430 ephemeris
  params.addParam<Real>("mu_moon", 4.9028e12, "Gravitational parameter G M of the Moon [m^3/s^2]");
  // astronomical unit (IAU 2012)
  params.addParam<Real>(
      "sun_distance", 1.495978707e11, "Mean distance of the Sun from the Earth [m]");
  // semi-major axis of the lunar orbit
  params.addParam<Real>("moon_distance", 3.844e8, "Mean distance of the Moon from the Earth [m]");
  params.addRangeCheckedParam<Real>(
      "body_tide_factor",
      1,
      "body_tide_factor>0",
      "Factor on the tide-generating force that accounts for the tide of the solid Earth, "
      "1 + k2 - h2 with the Love numbers k2 and h2, about 0.69. The default is a rigid Earth.");
  params.addParam<MooseEnum>(
      "sun_distance_model",
      MooseEnum("mean seasonal", "mean"),
      "Whether the Sun stays at its mean distance or follows the eccentric orbit of the Earth, "
      "which changes the solar tide by up to 5 percent over the year");
  return params;
}

SWEFVTidalForce::SWEFVTidalForce(const InputParameters & params)
  : FVElementalKernel(params),
    _h(getFunctor<ADReal>("h")),
    _seconds_per_time_unit(Real(MooseUnits(getParam<std::string>("time_unit")) / MooseUnits("s"))),
    _body_tide_factor(getParam<Real>("body_tide_factor")),
    _mu_sun(getParam<Real>("mu_sun")),
    _mu_moon(getParam<Real>("mu_moon")),
    _sun_distance(getParam<Real>("sun_distance")),
    _moon_distance(getParam<Real>("moon_distance")),
    _seasonal_sun_distance(getParam<MooseEnum>("sun_distance_model") == "seasonal"),
    _current_sun_distance(_sun_distance)
{
  if (_var.name() == getParam<MooseFunctorName>("hu"))
    _component = 0;
  else if (_var.name() == getParam<MooseFunctorName>("hv"))
    _component = 1;
  else if (_var.name() == getParam<MooseFunctorName>("hw"))
    _component = 2;
  else
    paramError("variable",
               "The kernel must act on one of the momentum variables 'hu', 'hv' or 'hw'.");

  if (!MooseUnits(getParam<std::string>("time_unit")).isTime())
    paramError("time_unit", "The unit must be a unit of time.");

  if (isParamValid("start_epoch") == isParamValid("start_datetime"))
    paramError("start_datetime", "Provide either 'start_epoch' or 'start_datetime'.");

  if (isParamValid("start_epoch"))
  {
    if (isParamSetByUser("utc_offset"))
      paramError("utc_offset", "'start_epoch' is in UTC, so no offset applies.");
    _start_epoch = getParam<Real>("start_epoch");
  }
  else
    try
    {
      _start_epoch = SWE::astro::toUnixEpoch(getParam<std::string>("start_datetime"),
                                             getParam<Real>("utc_offset"));
    }
    catch (const std::invalid_argument & e)
    {
      paramError("start_datetime", e.what());
    }
}

void
SWEFVTidalForce::initialSetup()
{
  timestepSetup();
}

void
SWEFVTidalForce::timestepSetup()
{
  // Sun and Moon move by less than 0.01 degrees relative to the Earth during a time step that
  // resolves gravity waves, so their positions are held fixed over the step
  const Real julian_date = SWE::astro::julianDate(_start_epoch + _t * _seconds_per_time_unit);
  _sun_direction = SWE::astro::sunDirection(julian_date);
  _moon_direction = SWE::astro::moonDirection(julian_date);
  if (_seasonal_sun_distance)
    _current_sun_distance = _sun_distance * SWE::astro::sunDistance(julian_date);
}

ADReal
SWEFVTidalForce::computeQpResidual()
{
  const RealVectorValue r = _current_elem->vertex_average();
  const RealVectorValue acceleration =
      SWE::astro::tidalAcceleration(r, _mu_sun, _sun_direction, _current_sun_distance) +
      SWE::astro::tidalAcceleration(r, _mu_moon, _moon_direction, _moon_distance);

  // Tangential part of the force h a, moved to the left-hand side of the momentum equation. The
  // gravitational parameters are per second squared, and the acceleration is linear in r, so it
  // has the length unit of the mesh and only the time unit needs converting.
  const auto normal = SWE::surfaceNormal(*_current_elem);
  const RealVectorValue tangential = acceleration - (acceleration * normal) * normal;
  return -_body_tide_factor * _h(makeElemArg(_current_elem), determineState()) *
         tangential(_component) * Utility::pow<2>(_seconds_per_time_unit);
}
