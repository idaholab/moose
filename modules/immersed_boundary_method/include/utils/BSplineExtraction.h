//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "libmesh/int_range.h"

#include <cstddef>
#include <vector>

/**
 * Closed form Bezier extraction of open uniform B-splines of degree one and two.
 *
 * An open uniform knot vector with n spans and degree p has n + p basis functions. On span e
 * the spline basis is a fixed linear combination of the p + 1 Bernstein polynomials of that span:
 * N_A = sum_b C_e[b][A] B_b. For p <= 2 every column of C_e has at most two nonzero entries,
 * each equal to one over the number of entries. support() returns that column for Bezier node b
 * of span e. greville() returns the Greville abscissa of control A, so that placing controls at
 * these abscissae reproduces the affine map exactly (Marsden identity).
 *
 * The header depends on no MOOSE or libMesh object so that the rules can be unit tested against
 * Cox-de Boor recursion.
 */
namespace BSplineExtraction
{
/// Greville abscissa (mean of p consecutive interior knots) of basis function i on [0,1]
inline double
greville(const std::size_t i, const unsigned int n, const unsigned int p)
{
  if (p == 1)
    return double(i) / n;
  if (i == 0)
    return 0;
  if (i > n)
    return 1;
  return 0.5 * (double(i - 1) / n + double(i) / n);
}

/// Nonzero entries of one extraction column: controls first .. first + count - 1, weight 1/count
struct ControlRange
{
  /// Index of the first control point
  std::size_t first = 0;
  /// Number of control points, each with weight 1 / count
  unsigned int count = 1;
};

/**
 * Extraction column for Bezier node b (0 <= b <= p) of span e (0 <= e < n). With degree two,
 * knot insertion averages two controls at each shared span endpoint; every other column
 * selects one control.
 */
inline ControlRange
support(const unsigned int e, const unsigned int b, const unsigned int n, const unsigned int p)
{
  if (p == 2 && b == 0 && e > 0)
    return {e, 2};
  if (p == 2 && b == 2 && e < n - 1)
    return {std::size_t(e) + 1, 2};
  return {std::size_t(e) + b, 1};
}

/// Open uniform knot vector on [0,1] with n spans and degree p (n + 2p + 1 knots)
inline std::vector<double>
openUniformKnots(const unsigned int n, const unsigned int p)
{
  std::vector<double> knots(p, 0.0);
  for (const auto k : libMesh::make_range(n + 1))
    knots.push_back(double(k) / n);
  knots.insert(knots.end(), p, 1.0);
  return knots;
}

/// Reference Cox-de Boor evaluation of basis function i of degree p at x (closed at x == 1)
inline double
coxDeBoor(const std::vector<double> & knots,
          const unsigned int p,
          const std::size_t i,
          const double x)
{
  if (p == 0)
  {
    const bool last_span = knots[i + 1] == knots.back() && knots[i] < knots[i + 1];
    return (knots[i] <= x && x < knots[i + 1]) || (last_span && x == knots.back()) ? 1.0 : 0.0;
  }
  double value = 0.0;
  if (knots[i + p] > knots[i])
    value += (x - knots[i]) / (knots[i + p] - knots[i]) * coxDeBoor(knots, p - 1, i, x);
  if (knots[i + p + 1] > knots[i + 1])
    value += (knots[i + p + 1] - x) / (knots[i + p + 1] - knots[i + 1]) *
             coxDeBoor(knots, p - 1, i + 1, x);
  return value;
}
} // namespace BSplineExtraction
