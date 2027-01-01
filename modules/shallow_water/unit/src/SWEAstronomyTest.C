//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "gtest/gtest.h"

#include "SWEAstronomy.h"

#include "libmesh/libmesh.h"

using namespace SWE::astro;

namespace
{
const Real degrees = libMesh::pi / 180.0;
}

TEST(SWEAstronomyTest, epoch)
{
  EXPECT_EQ(toUnixEpoch("1970-01-01 00:00:00", 0), 0);
  // 2000-01-01 12:00 UTC is the epoch J2000.0
  EXPECT_EQ(julianDate(toUnixEpoch("2000-01-01 12:00", 0)), 2451545.0);
  // leap day of a leap year
  EXPECT_EQ(toUnixEpoch("2024-03-01 00:00", 0) - toUnixEpoch("2024-02-28 00:00", 0), 2 * 86400);
  // 17:00 in a zone six hours behind UTC is 23:00 UTC
  EXPECT_EQ(toUnixEpoch("2025-09-08 17:00", -6), toUnixEpoch("2025-09-08 23:00:00", 0));
  EXPECT_THROW(toUnixEpoch("yesterday", 0), std::invalid_argument);
  EXPECT_THROW(toUnixEpoch("2025-13-01 00:00", 0), std::invalid_argument);
}

TEST(SWEAstronomyTest, siderealTime)
{
  // Meeus, Astronomical Algorithms, 2nd ed., example 12.a: 1987 April 10, 0h UT,
  // mean sidereal time 13h 10m 46.3668s
  const Real gmst = greenwichSiderealTime(julianDate(toUnixEpoch("1987-04-10 00:00", 0)));
  EXPECT_NEAR(gmst / degrees, 15.0 * (13.0 + 10.0 / 60.0 + 46.3668 / 3600.0), 1e-5);
}

TEST(SWEAstronomyTest, sun)
{
  // Meeus, example 25.a: 1992 October 13, 0h, apparent right ascension 198.38083 and
  // declination -7.78507 degrees. The formulas used here are accurate to 0.01 degrees.
  const Real jd = julianDate(toUnixEpoch("1992-10-13 00:00", 0));
  const auto [ra, dec] = sunAngles(jd);
  EXPECT_NEAR(ra / degrees, 198.38083, 0.02);
  EXPECT_NEAR(dec / degrees, -7.78507, 0.02);
  // ibid.: radius vector 0.99766 AU
  EXPECT_NEAR(sunDistance(jd), 0.99766, 2e-4);
}

TEST(SWEAstronomyTest, moon)
{
  // Meeus, example 47.a: 1992 April 12, 0h, apparent right ascension 134.688470 and
  // declination 13.768368 degrees. The truncated series is accurate to about 0.1 degrees.
  const auto [ra, dec] = moonAngles(julianDate(toUnixEpoch("1992-04-12 00:00", 0)));
  EXPECT_NEAR(ra / degrees, 134.688470, 0.1);
  EXPECT_NEAR(dec / degrees, 13.768368, 0.1);
}

TEST(SWEAstronomyTest, earthFixedDirection)
{
  // At the March equinox of 2025 (March 20, 09:01 UTC) the Sun is above the equator. At 12:00 UTC
  // it is above the Greenwich meridian up to the equation of time, which is -7.5 minutes on that
  // date: the Sun has not reached the meridian yet and stands 1.9 degrees east of it, close to
  // the +x axis and slightly toward +y. The angle below is the east longitude.
  const auto d = sunDirection(julianDate(toUnixEpoch("2025-03-20 12:00", 0)));
  EXPECT_NEAR(d.norm(), 1.0, 1e-14);
  EXPECT_NEAR(d(2), 0.0, 2e-3);
  EXPECT_NEAR(std::atan2(d(1), d(0)) / degrees, 1.9, 0.1);

  // six hours later the Earth has turned by 90 degrees and the Sun is above 90 degrees west (-y)
  const auto d6 = sunDirection(julianDate(toUnixEpoch("2025-03-20 18:00", 0)));
  EXPECT_NEAR(d6(1), -1.0, 2e-3);
}

TEST(SWEAstronomyTest, tidalAcceleration)
{
  const libMesh::VectorValue<Real> direction(0, 0, 1);
  const Real mu = 4.9028e12;
  const Real distance = 3.844e8;
  const Real radius = 6.371e6;
  const Real scale = mu * radius / (distance * distance * distance);

  // below the body and on the far side the acceleration points away from the center of the Earth
  // with twice the magnitude of the inward acceleration on the great circle in between
  const auto below = tidalAcceleration({0, 0, radius}, mu, direction, distance);
  const auto far_side = tidalAcceleration({0, 0, -radius}, mu, direction, distance);
  const auto between = tidalAcceleration({radius, 0, 0}, mu, direction, distance);
  EXPECT_NEAR(below(2), 2 * scale, 1e-12 * scale);
  EXPECT_NEAR(far_side(2), -2 * scale, 1e-12 * scale);
  EXPECT_NEAR(between(0), -scale, 1e-12 * scale);
  // the lunar tidal acceleration is about 1.1e-6 m/s^2
  EXPECT_NEAR(below(2), 1.1e-6, 1e-7);
}
