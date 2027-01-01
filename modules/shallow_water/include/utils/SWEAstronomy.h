//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "MooseTypes.h"

#include "libmesh/vector_value.h"

#include <string>
#include <utility>

namespace SWE
{
/**
 * Low-precision positions of the Sun and the Moon and the tide-generating acceleration they
 * exert on the Earth. Directions are accurate to about 0.1 degrees, which is ample for tidal
 * forcing. The difference between universal and dynamical time, about one minute, is neglected.
 *
 * The Earth-fixed frame has its origin at the center of the Earth and z along the rotation axis
 * toward the north pole. The Greenwich meridian crosses the equator on the +x axis and the
 * meridian of 90 degrees east on the +y axis (the Earth-centered, Earth-fixed convention).
 */
namespace astro
{
/**
 * Seconds since 1970-01-01 00:00:00 UTC of a calendar date and time of the proleptic Gregorian
 * calendar.
 * @param datetime "YYYY-MM-DD HH:MM" or "YYYY-MM-DD HH:MM:SS"
 * @param utc_offset_hours offset of the time zone of datetime from UTC, positive east
 * @throws std::invalid_argument if datetime cannot be parsed
 */
Real toUnixEpoch(const std::string & datetime, Real utc_offset_hours);

/// Julian date of a time given in seconds since 1970-01-01 00:00:00 UTC
Real julianDate(Real unix_epoch);

/// Greenwich mean sidereal time in radians
Real greenwichSiderealTime(Real julian_date);

/// Geocentric right ascension and declination of the Sun in radians
std::pair<Real, Real> sunAngles(Real julian_date);

/// Geocentric right ascension and declination of the Moon in radians
std::pair<Real, Real> moonAngles(Real julian_date);

/// Distance between Earth and Sun in astronomical units
Real sunDistance(Real julian_date);

/// Unit vector in the Earth-fixed frame toward a body with the given right ascension and
/// declination
libMesh::VectorValue<Real> earthFixedDirection(Real right_ascension, Real declination, Real gmst);

/// Unit vector in the Earth-fixed frame toward the Sun
libMesh::VectorValue<Real> sunDirection(Real julian_date);

/// Unit vector in the Earth-fixed frame toward the Moon
libMesh::VectorValue<Real> moonDirection(Real julian_date);

/**
 * Tide-generating acceleration of a distant body at the geocentric position r: the attraction of
 * the body at r minus its attraction at the center of the Earth, to leading order in |r| /
 * distance.
 * @param r geocentric position
 * @param mu gravitational parameter G M of the body
 * @param direction unit vector from the center of the Earth toward the body
 * @param distance distance of the body from the center of the Earth
 */
libMesh::VectorValue<Real> tidalAcceleration(const libMesh::VectorValue<Real> & r,
                                             Real mu,
                                             const libMesh::VectorValue<Real> & direction,
                                             Real distance);
} // namespace astro
} // namespace SWE
