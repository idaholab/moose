//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "gtest/gtest.h"

#include "libmesh/int_range.h"

#include "BSplineExtraction.h"

#include <array>
#include <cmath>

namespace
{
/// Bernstein polynomial b of degree p at local coordinate t in [0, 1]
double
bernstein(const unsigned int p, const unsigned int b, const double t)
{
  if (p == 1)
    return b == 0 ? 1 - t : t;
  const std::array<double, 3> values = {(1 - t) * (1 - t), 2 * t * (1 - t), t * t};
  return values[b];
}

/// Spline basis function i on span e, assembled from the extraction columns
double
extracted(const unsigned int n,
          const unsigned int p,
          const unsigned int e,
          const std::size_t i,
          const double t)
{
  double value = 0;
  for (const auto b : libMesh::make_range(p + 1))
  {
    const auto range = BSplineExtraction::support(e, b, n, p);
    if (i >= range.first && i < range.first + range.count)
      value += bernstein(p, b, t) / range.count;
  }
  return value;
}

// Roundoff allowance for basis values of order one built from a few products and sums.
const double tolerance = 1e-14;
}

TEST(BSplineExtractionTest, matchesCoxDeBoor)
{
  for (const unsigned int p : {1u, 2u})
    for (const unsigned int n : {1u, 2u, 3u, 7u})
    {
      const auto knots = BSplineExtraction::openUniformKnots(n, p);
      ASSERT_EQ(knots.size(), n + 2 * p + 1);
      for (const auto e : libMesh::make_range(n))
        for (const double t : {0.0, 0.125, 0.5, 0.875, 1.0})
        {
          // The last sample of an interior span is evaluated from the left.
          const double x = (e + t) / n;
          if (t == 1.0 && e + 1 < n)
            continue;
          for (const auto i : libMesh::make_range(n + p))
            EXPECT_NEAR(
                extracted(n, p, e, i, t), BSplineExtraction::coxDeBoor(knots, p, i, x), tolerance)
                << "degree " << p << ", spans " << n << ", span " << e << ", basis " << i;
        }
    }
}

TEST(BSplineExtractionTest, grevilleReproducesIdentity)
{
  for (const unsigned int p : {1u, 2u})
    for (const unsigned int n : {1u, 2u, 5u})
      for (const auto e : libMesh::make_range(n))
        for (const double t : {0.0, 0.3, 0.75})
        {
          double unity = 0, position = 0;
          for (const auto i : libMesh::make_range(n + p))
          {
            const double value = extracted(n, p, e, i, t);
            unity += value;
            position += BSplineExtraction::greville(i, n, p) * value;
          }
          EXPECT_NEAR(unity, 1.0, tolerance);
          EXPECT_NEAR(position, (e + t) / n, tolerance);
        }
}
