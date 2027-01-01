//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SWEAstronomy.h"
#include "MathUtils.h"

#include "libmesh/libmesh.h"
#include "libmesh/utility.h"

#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace SWE
{
namespace astro
{
namespace
{
const Real degrees = libMesh::pi / 180.0;
const Real seconds_per_day = 86400.0;
/// Julian date of 1970-01-01 00:00:00 UTC
const Real jd_unix_epoch = 2440587.5;
/// Julian date of the epoch J2000.0, 2000-01-01 12:00:00
const Real jd_j2000 = 2451545.0;
/// days per Julian century
const Real days_per_century = 36525.0;

/// Angle in degrees wrapped into [0, 360)
Real
wrap360(const Real d)
{
  const Real w = std::fmod(d, 360.0);
  return w < 0 ? w + 360.0 : w;
}

/// Days from 1970-01-01 to a date of the proleptic Gregorian calendar
long long
daysFromCivil(int y, const unsigned int m, const unsigned int d)
{
  // The calendar repeats every 400 years (an era of 146097 days). Years are counted from March,
  // so that the leap day is the last day of the year; 719468 is the number of days from
  // 0000-03-01 to 1970-01-01.
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned int yoe = static_cast<unsigned int>(y - era * 400);
  // day of the year from the month: months of 31, 30, 31, 30, 31 days repeat every 153 days
  const unsigned int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return static_cast<long long>(era) * 146097 + static_cast<long long>(doe) - 719468;
}

/// Mean obliquity of the ecliptic in radians (Meeus, Astronomical Algorithms, 2nd ed., eq. 22.2,
/// truncated after the linear term)
Real
obliquity(const Real julian_date)
{
  const Real T = (julian_date - jd_j2000) / days_per_century;
  return (23.439291 - 0.0130042 * T) * degrees;
}

/// Right ascension and declination of a point with the given ecliptic longitude and latitude
std::pair<Real, Real>
eclipticToEquatorial(const Real longitude, const Real latitude, const Real eps)
{
  const Real x = std::cos(latitude) * std::cos(longitude);
  const Real y_ecl = std::cos(latitude) * std::sin(longitude);
  const Real z_ecl = std::sin(latitude);
  const Real y = y_ecl * std::cos(eps) - z_ecl * std::sin(eps);
  const Real z = y_ecl * std::sin(eps) + z_ecl * std::cos(eps);

  const Real ra = std::atan2(y, x);
  return {ra < 0 ? ra + 2 * libMesh::pi : ra, std::asin(MathUtils::clamp(z, -1.0, 1.0))};
}
} // namespace

Real
toUnixEpoch(const std::string & datetime, const Real utc_offset_hours)
{
  int year, month, day, hour, minute, second = 0;
  // the seconds are optional, so five or six fields must be read
  const int fields = std::sscanf(
      datetime.c_str(), "%d-%d-%d %d:%d:%d", &year, &month, &day, &hour, &minute, &second);
  if (fields < 5 || month < 1 || month > 12 || day < 1 || day > 31 || hour < 0 || hour > 23 ||
      minute < 0 || minute > 59 || second < 0 || second > 60)
    throw std::invalid_argument("Invalid date and time '" + datetime +
                                "', expected YYYY-MM-DD HH:MM or YYYY-MM-DD HH:MM:SS");

  const Real local =
      daysFromCivil(year, month, day) * seconds_per_day + hour * 3600.0 + minute * 60.0 + second;
  return local - utc_offset_hours * 3600.0;
}

Real
julianDate(const Real unix_epoch)
{
  return jd_unix_epoch + unix_epoch / seconds_per_day;
}

Real
greenwichSiderealTime(const Real julian_date)
{
  // Meeus, Astronomical Algorithms, 2nd ed., eq. 12.4 (mean sidereal time at Greenwich, IAU 1982)
  const Real d = julian_date - jd_j2000;
  const Real T = d / days_per_century;
  return wrap360(280.46061837 + 360.98564736629 * d + 0.000387933 * T * T -
                 T * T * T / 38710000.0) *
         degrees;
}

std::pair<Real, Real>
sunAngles(const Real julian_date)
{
  // Low-precision formulas of The Astronomical Almanac, accurate to 0.01 degrees between 1950
  // and 2050: mean longitude L and mean anomaly g of the Sun and its ecliptic longitude
  const Real n = julian_date - jd_j2000;
  const Real L = wrap360(280.460 + 0.9856474 * n);
  const Real g = wrap360(357.528 + 0.9856003 * n) * degrees;
  const Real longitude = (L + 1.915 * std::sin(g) + 0.020 * std::sin(2 * g)) * degrees;

  return eclipticToEquatorial(longitude, 0, obliquity(julian_date));
}

Real
sunDistance(const Real julian_date)
{
  // The Astronomical Almanac, low-precision formula in terms of the mean anomaly g
  const Real g = (357.528 + 0.9856003 * (julian_date - jd_j2000)) * degrees;
  return 1.00014 - 0.01671 * std::cos(g) - 0.00014 * std::cos(2 * g);
}

std::pair<Real, Real>
moonAngles(const Real julian_date)
{
  // Meeus, Astronomical Algorithms, 2nd ed., ch. 47: mean longitude Lp, mean elongation D, mean
  // anomaly of the Sun M and of the Moon Mp, and argument of latitude F of the Moon, in degrees
  const Real T = (julian_date - jd_j2000) / days_per_century;
  const Real T2 = T * T;
  const Real T3 = T2 * T;
  const Real T4 = T3 * T;
  const Real Lp =
      218.3164477 + 481267.88123421 * T - 0.0015786 * T2 + T3 / 538841.0 - T4 / 65194000.0;
  const Real D =
      (297.8501921 + 445267.1114034 * T - 0.0018819 * T2 + T3 / 545868.0 - T4 / 113065000.0) *
      degrees;
  const Real M = (357.5291092 + 35999.0502909 * T - 0.0001536 * T2 + T3 / 24490000.0) * degrees;
  const Real Mp =
      (134.9633964 + 477198.8675055 * T + 0.0087414 * T2 + T3 / 69699.0 - T4 / 14712000.0) *
      degrees;
  const Real F =
      (93.2720950 + 483202.0175233 * T - 0.0036539 * T2 - T3 / 3526000.0 + T4 / 863310000.0) *
      degrees;
  // eccentricity of the orbit of the Earth relative to J2000, which scales the terms with M
  const Real E = 1.0 - 0.002516 * T - 0.0000074 * T2;

  // periodic terms of the longitude in degrees, ibid., table 47.A, down to 0.01 degrees
  const Real longitude =
      Lp + 6.288774 * std::sin(Mp) + 1.274027 * std::sin(2 * D - Mp) + 0.658314 * std::sin(2 * D) +
      0.213618 * std::sin(2 * Mp) - 0.185116 * E * std::sin(M) - 0.114332 * std::sin(2 * F) +
      0.058793 * std::sin(2 * D - 2 * Mp) + 0.057066 * E * std::sin(2 * D - M - Mp) +
      0.053322 * std::sin(2 * D + Mp) + 0.045758 * E * std::sin(2 * D - M) -
      0.040923 * E * std::sin(M - Mp) - 0.034720 * std::sin(D) - 0.030383 * E * std::sin(M + Mp) +
      0.015327 * std::sin(2 * D - 2 * F) - 0.012528 * std::sin(Mp + 2 * F) +
      0.010980 * std::sin(Mp - 2 * F);

  // periodic terms of the latitude in degrees, ibid., table 47.B, down to 0.01 degrees
  const Real latitude = 5.128122 * std::sin(F) + 0.280602 * std::sin(Mp + F) +
                        0.277693 * std::sin(Mp - F) + 0.173237 * std::sin(2 * D - F) +
                        0.055413 * std::sin(2 * D - Mp + F) + 0.046271 * std::sin(2 * D - Mp - F) +
                        0.032573 * std::sin(2 * D + F) + 0.017198 * std::sin(2 * Mp + F);

  return eclipticToEquatorial(
      wrap360(longitude) * degrees, latitude * degrees, obliquity(julian_date));
}

libMesh::VectorValue<Real>
earthFixedDirection(const Real right_ascension, const Real declination, const Real gmst)
{
  // the hour angle west of Greenwich is the sidereal time minus the right ascension, so the
  // longitude of the point below the body, measured east from Greenwich, is its negative
  const Real longitude = right_ascension - gmst;
  // Greenwich lies on the +x axis and 90 degrees east on the +y axis
  return {std::cos(declination) * std::cos(longitude),
          std::cos(declination) * std::sin(longitude),
          std::sin(declination)};
}

libMesh::VectorValue<Real>
sunDirection(const Real julian_date)
{
  const auto [ra, dec] = sunAngles(julian_date);
  return earthFixedDirection(ra, dec, greenwichSiderealTime(julian_date));
}

libMesh::VectorValue<Real>
moonDirection(const Real julian_date)
{
  const auto [ra, dec] = moonAngles(julian_date);
  return earthFixedDirection(ra, dec, greenwichSiderealTime(julian_date));
}

libMesh::VectorValue<Real>
tidalAcceleration(const libMesh::VectorValue<Real> & r,
                  const Real mu,
                  const libMesh::VectorValue<Real> & direction,
                  const Real distance)
{
  // Gradient of the degree-two term of the potential of the body, mu / distance^3 * (3 (d . r)^2 -
  // |r|^2) / 2. The acceleration points toward the body below it and on the far side away from
  // it, and toward the center of the Earth on the great circle in between.
  return mu / libMesh::Utility::pow<3>(distance) * (3.0 * direction * (direction * r) - r);
}
} // namespace astro
} // namespace SWE
