//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ImmersedCutCellQuadrature.h"
#include "MooseError.h"
#include "MooseTypes.h"

#include "libmesh/bounding_box.h"
#include "libmesh/elem.h"
#include "libmesh/enum_quadrature_type.h"
#include "libmesh/node.h"
#include "libmesh/quadrature_gauss.h"
#include "libmesh/quadrature.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <tuple>
#include <vector>

// Recognize affine Cartesian cells and map the tensor Gauss points.
namespace ImmersedCartesianGrid
{
/// Physical direction and signed length of the reference edge starting at vertex zero.
std::pair<unsigned int, Real> referenceEdge(const libMesh::Elem & elem, unsigned int ref);

/// The bounds of an affine, axis aligned QUAD4/QUAD9/HEX8/HEX27, or nothing for any other cell.
/// The check covers the quadratic nodes and the rational weights of a spline element; the local
/// reference axes may be permuted or reversed.
std::optional<libMesh::BoundingBox> bounds(const libMesh::Elem & elem);

/// bounds() for a two dimensional cell, nothing otherwise
std::optional<libMesh::BoundingBox> rectangle(const libMesh::Elem & elem);

/// bounds() for a three dimensional cell, nothing otherwise
std::optional<libMesh::BoundingBox> box3D(const libMesh::Elem & elem);
} // namespace ImmersedCartesianGrid

/// Map a Cartesian tensor product to the active ordering of an affine QUAD/HEX Gauss rule.
class ImmersedGaussGrid
{
public:
  using LineRule = std::pair<std::vector<Real>, std::vector<Real>>;
  static LineRule lineRule(unsigned int n);

  ImmersedGaussGrid(const libMesh::Elem & elem, const libMesh::QBase & rule);

  libMesh::Point referencePoint(double x, double y, double z = 0) const;

  void multipliers(const std::vector<Real> & fitted, std::vector<Real> & alpha) const;
  /// One dimensional Gauss nodes and weights on [-1, 1] of the tensor rule
  std::vector<Real> nodes, weights;

private:
  /// Reference axis that maps to each physical axis
  std::array<unsigned int, 3> _axis{};
  /// Orientation, +1 or -1, of that reference axis along the physical axis
  std::array<int, 3> _sign{};
  /// The tensor Gauss volume rule
  const libMesh::QBase & _rule;
  /// Tensor index of each point of the rule, x varying fastest
  std::vector<unsigned int> _indices;
};

// Orient and integrate facets in physical coordinates.
class SurfaceElementSet;
class KDTree;
class PointInSurfaceCheckInterface;

namespace ImmersedFacetGeometry
{
Real maxRadius(const SurfaceElementSet & surface);

std::vector<RealVectorValue> outwardNormals(const SurfaceElementSet & surface,
                                            const PointInSurfaceCheckInterface & in_out,
                                            bool domain_inside,
                                            Real orientation_offset,
                                            KDTree & facet_tree,
                                            Real max_radius);
} // namespace ImmersedFacetGeometry

namespace ImmersedFacetQuadrature
{
template <typename Emit>
libMesh::Real
integrateClippedEdge(const libMesh::Elem & edge,
                     const libMesh::BoundingBox & box,
                     const libMesh::TypeVector<libMesh::Real> & normal,
                     const libMesh::QBase & rule,
                     Emit emit)
{
  using namespace libMesh;
  const auto & start = edge.point(0);
  const auto & end = edge.point(1);
  if (start(2) != box.min()(2) || end(2) != box.min()(2))
    return 0; // An edge off the cell plane has zero overlap; global coverage checks the facet.

  const auto at_plane = [&](unsigned int d, Real plane)
  {
    const ImmersedFacetClipping::SegmentParameter t(start(d), end(d), plane);
    Point p = start;
    p(d) = plane;
    p(1 - d) = t.interpolate(start(1 - d), end(1 - d));
    return p;
  };
  Point first = start, last = end;
  for (const auto d : make_range(2))
  {
    const Real lo = box.min()(d), hi = box.max()(d);
    if (start(d) == end(d))
    {
      const Real x = start(d);
      // Only the cell on the inward (-normal) side owns a coincident edge.
      if (x < lo || x > hi || (x == lo && normal(d) > 0) || (x == hi && normal(d) < 0))
        return 0;
    }
    else
    {
      Point & lower = start(d) < end(d) ? first : last;
      Point & upper = start(d) < end(d) ? last : first;
      if (lower(d) >= hi || upper(d) <= lo)
        return 0;
      if (lower(d) < lo)
        lower = at_plane(d, lo);
      if (upper(d) > hi)
        upper = at_plane(d, hi);
    }
  }
  const Point delta = last - first;
  const Real length = delta.norm();
  if (length == 0)
    return 0;
  for (const auto q : make_range(rule.n_points()))
    emit(first + (0.5 * (1 + rule.qp(q)(0))) * delta, 0.5 * length * rule.w(q));
  return length / (end - start).norm();
}

template <typename Emit>
libMesh::Real
integrateClippedTriangle(const libMesh::Elem & tri,
                         const libMesh::BoundingBox & box,
                         const libMesh::TypeVector<libMesh::Real> & normal,
                         const libMesh::QBase & rule,
                         Emit emit)
{
  using namespace libMesh;
  using Vertex = std::array<Real, 3>;
  std::vector<Vertex> polygon, scratch;
  for (const auto n : make_range(3))
    polygon.push_back({tri.point(n)(0), tri.point(n)(1), tri.point(n)(2)});
  for (const auto d : make_range(3))
  {
    const Real lo = box.min()(d), hi = box.max()(d), x = tri.point(0)(d);
    if (x == tri.point(1)(d) && x == tri.point(2)(d) &&
        ((x == lo && normal(d) > 0) || (x == hi && normal(d) < 0)))
      return 0;
    ImmersedFacetClipping::clip(polygon, d, lo, true, scratch);
    ImmersedFacetClipping::clip(polygon, d, hi, false, scratch);
    if (polygon.size() < 3)
      return 0;
  }

  // A clipped triangle is convex. Fan triangles inherit the original plane and winding.
  const auto point = [](const Vertex & v) { return Point(v[0], v[1], v[2]); };
  const Point origin = point(polygon.front());
  Real twice_area = 0;
  for (std::size_t i = 1; i + 1 < polygon.size(); ++i)
  {
    const Point du = point(polygon[i]) - origin;
    const Point dv = point(polygon[i + 1]) - origin;
    const Real jac = du.cross(dv).norm();
    if (jac == 0)
      continue;
    for (const auto q : make_range(rule.n_points()))
      emit(origin + rule.qp(q)(0) * du + rule.qp(q)(1) * dv, jac * rule.w(q));
    twice_area += jac;
  }
  return twice_area / ((tri.point(1) - tri.point(0)).cross(tri.point(2) - tri.point(0))).norm();
}
} // namespace ImmersedFacetQuadrature
