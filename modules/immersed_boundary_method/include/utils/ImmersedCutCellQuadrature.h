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

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

// Clip in cell local coordinates.
namespace ImmersedFacetClipping
{
// Parameter of a line/plane intersection. Compensate the division before
// interpolating coordinates; distant facets crossing a small cell lose local
// digits if the rounded t is used directly in a + t*(b-a).
struct SegmentParameter
{
  SegmentParameter(double start, double end, double plane);

  double interpolate(double a, double b) const;

  /// Whether the end point, which is nearer the plane, is the base of the interpolation
  bool reverse;
  /// Rounded parameter of the crossing and its rounding error
  double t, dt;
};

inline SegmentParameter::SegmentParameter(double start, double end, double plane)
  : reverse(std::abs(plane - end) < std::abs(plane - start) ||
            (std::abs(plane - end) == std::abs(plane - start) && end < start))
{
  // The endpoint nearer the plane is the base of the interpolation. A tie is broken by the
  // coordinate value, so that the two facets sharing an edge, which traverse it in opposite
  // directions, compute bitwise the same crossing: a + t(b-a) and b + t(a-b) can differ in
  // the last bit when the midpoint is not representable, and the sections then fail to close.
  if (reverse)
    std::swap(start, end);
  const double span = end - start;
  const double distance = plane - start;
  t = distance / span;
  dt = std::fma(-t, span, distance) / span;
}

inline double
SegmentParameter::interpolate(double a, double b) const
{
  if (reverse)
    std::swap(a, b);
  return std::fma(dt, b - a, std::fma(t, b - a, a));
}

// Sutherland-Hodgman clipping against one Cartesian half space. Strict straddles
// generate intersections; a vertex on the plane is copied exactly once.
template <class Vertex>
void
clip(std::vector<Vertex> & polygon,
     unsigned int axis,
     double plane,
     bool keep_above,
     std::vector<Vertex> & scratch)
{
  if (polygon.empty())
    return;
  scratch.clear();
  const auto sign = keep_above ? 1.0 : -1.0;
  const Vertex * previous = &polygon.back();
  double old_side = sign * ((*previous)[axis] - plane);
  for (const auto & current : polygon)
  {
    const double side = sign * (current[axis] - plane);
    if ((old_side < 0 && side > 0) || (old_side > 0 && side < 0))
    {
      const SegmentParameter parameter((*previous)[axis], current[axis], plane);
      Vertex p = *previous;
      for (const auto d : libMesh::make_range(3))
        p[d] = parameter.interpolate((*previous)[d], current[d]);
      p[axis] = plane;
      scratch.push_back(p);
    }
    if (side >= 0)
      scratch.push_back(current);
    previous = &current;
    old_side = side;
  }
  polygon.swap(scratch);
}
} // namespace ImmersedFacetClipping

// Cardinal polynomials of the one dimensional Gauss nodes.
namespace ImmersedPolygonQuadrature
{
/// Cardinal basis of the supplied distinct one dimensional nodes.
class GaussCardinal
{
public:
  explicit GaussCardinal(const std::vector<double> & nodes);

  void evaluate(double x, std::vector<double> & values) const;

private:
  /// The interpolation nodes
  const std::vector<double> & _nodes;
  /// Inverse of the product of the node differences of each cardinal polynomial
  std::vector<double> _inverse;
};

} // namespace ImmersedPolygonQuadrature

// Planar integration on closed edge loops.
namespace ImmersedPolygonQuadrature
{
/// Planar edge from (x0, y0) to (x1, y1)
struct Segment
{
  double x0, y0, x1, y1;
};

/// Axis aligned rectangle
struct Box
{
  double xmin, xmax, ymin, ymax;
};

namespace detail
{
// These edges are clipped in x and expressed in reference coordinates. An edge can be
// above or below the cell: its crossing still contributes to the inside/outside parity.
struct Edge
{
  double left, right, y_left, y_right;

  double height(double x) const;
};

inline double
Edge::height(double x) const
{
  return ImmersedFacetClipping::SegmentParameter(left, right, x).interpolate(y_left, y_right);
}
} // namespace detail

/**
 * Emit positive weight quadrature points for the intersection of an axis aligned rectangle
 * with a polygonal domain. The input contains all edges of closed, nonintersecting polygon
 * loops. Loop orientation and ordering are immaterial. Nested loops alternate material and
 * void. Set domain_is_inside=false to integrate the complementary region within the cell.
 *
 * The supplied one dimensional Gauss abscissae and weights are on [-1,1]. emit(xi,eta,w)
 * receives reference cell coordinates and weights; the caller applies the element Jacobian.
 * An n-point Gauss rule integrates every polynomial of total degree <= 2n-2 on each cut
 * strip: analytically integrating a degree-b monomial in y raises its x degree by at most b+1.
 */
template <class LinePoints, class LineWeights, class Emit>
void
integrate(const std::vector<Segment> & segments,
          const Box & box,
          const LinePoints & gauss_points,
          const LineWeights & gauss_weights,
          Emit emit,
          bool domain_is_inside = true)
{
  if (!(box.xmax > box.xmin && box.ymax > box.ymin))
    throw std::invalid_argument("Polygon quadrature requires a positive area cell");
  if (gauss_points.empty() || gauss_points.size() != gauss_weights.size())
    throw std::invalid_argument("Polygon quadrature requires matching Gauss points and weights");

  const double width = box.xmax - box.xmin;
  const double height = box.ymax - box.ymin;
  const auto ref_x = [&](double x) { return 2.0 * ((x - box.xmin) / width) - 1.0; };
  const auto ref_y = [&](double y) { return 2.0 * ((y - box.ymin) / height) - 1.0; };
  std::vector<double> breaks{-1.0, 1.0};
  std::vector<detail::Edge> edges;
  for (auto s : segments)
  {
    if (s.x1 < s.x0)
    {
      std::swap(s.x0, s.x1);
      std::swap(s.y0, s.y1);
    }
    const double left = std::max(s.x0, box.xmin);
    const double right = std::min(s.x1, box.xmax);
    if (right <= left)
      continue; // Vertical edges and contacts of zero area.
    const auto edge_y = [&](double x)
    {
      // Express endpoint heights relative to the cell before interpolating so a
      // translation of the entire geometry does not dominate a small cut height.
      return ImmersedFacetClipping::SegmentParameter(s.x0, s.x1, x)
          .interpolate(ref_y(s.y0), ref_y(s.y1));
    };
    const detail::Edge edge{ref_x(left), ref_x(right), edge_y(left), edge_y(right)};
    if (edge.right <= edge.left)
      continue;
    edges.push_back(edge);
    breaks.push_back(edge.left);
    breaks.push_back(edge.right);
    // Clipping a sloped edge at a horizontal cell face changes the integration limit.
    for (const double face : {-1.0, 1.0})
      if (face > std::min(edge.y_left, edge.y_right) && face < std::max(edge.y_left, edge.y_right))
      {
        breaks.push_back(ImmersedFacetClipping::SegmentParameter(edge.y_left, edge.y_right, face)
                             .interpolate(edge.left, edge.right));
      }
  }
  std::sort(breaks.begin(), breaks.end());
  breaks.erase(std::unique(breaks.begin(), breaks.end()), breaks.end());

  std::vector<std::pair<double, const detail::Edge *>> crossings;
  crossings.reserve(edges.size());
  for (const auto slab : libMesh::make_range(std::size_t(1), breaks.size()))
  {
    const double left = breaks[slab - 1];
    const double right = breaks[slab];
    const double mid = (left + right) / 2.0;
    const double half_width = (right - left) / 2.0;
    crossings.clear();
    for (const auto & edge : edges)
      if (edge.left <= left && edge.right >= right)
        crossings.emplace_back(edge.height(mid), &edge);
    if (crossings.size() % 2)
      throw std::domain_error("Polygon quadrature found an unpaired crossing; check closed loops");
    // With simple disjoint loops, heights remain in this order throughout an open slab.
    std::sort(crossings.begin(),
              crossings.end(),
              [](const auto & a, const auto & b) { return a.first < b.first; });

    for (const auto qx : libMesh::index_range(gauss_points))
    {
      const double x = mid + half_width * gauss_points[qx];
      const double wx = half_width * gauss_weights[qx];
      double bottom = -1.0;
      bool selected = !domain_is_inside;
      for (std::size_t j = 0; j <= crossings.size(); ++j)
      {
        const double top =
            j == crossings.size() ? 1.0 : std::clamp(crossings[j].second->height(x), -1.0, 1.0);
        if (selected && top > bottom)
        {
          const double cy = (bottom + top) / 2.0;
          const double hy = (top - bottom) / 2.0;
          for (const auto qy : libMesh::index_range(gauss_points))
            emit(x, cy + hy * gauss_points[qy], wx * hy * gauss_weights[qy]);
        }
        bottom = top;
        selected = !selected;
      }
    }
  }
}
} // namespace ImmersedPolygonQuadrature

namespace ImmersedPolygonQuadrature
{
/**
 * Integrate the tensor cardinal polynomials at the original Gauss nodes over the polygon.
 * The resulting weights integrate the interpolant at those nodes. With n points per axis,
 * all polynomials in Q_(n-1) are exact on affine boxes. Individual fitted weights may be
 * negative. Coefficients and material laws must have smooth extensions to the background.
 * Return reference weights including the fictitious contribution, with x varying fastest.
 */
std::vector<double> momentWeights(const std::vector<Segment> & segments,
                                  const Box & box,
                                  const std::vector<double> & nodes,
                                  const std::vector<double> & weights,
                                  bool inside,
                                  double epsilon);

// Three dimensional integration on oriented triangle shells.
/// Triangle with vertices a, b and c
struct Triangle
{
  std::array<double, 3> a, b, c;
};

/// Axis aligned box
struct Box3D
{
  double xmin, xmax, ymin, ymax, zmin, zmax;

  /// Map both volume integration rules to the same reference cell.
  std::array<double, 3> reference(const std::array<double, 3> & p) const;
};

inline std::array<double, 3>
Box3D::reference(const std::array<double, 3> & p) const
{
  return {2 * ((p[0] - xmin) / (xmax - xmin)) - 1,
          2 * ((p[1] - ymin) / (ymax - ymin)) - 1,
          2 * ((p[2] - zmin) / (zmax - zmin)) - 1};
}

/// Restrict a facet to the xy column. Keep its entire height for flux and parity tests.
void clipColumn(std::vector<std::array<double, 3>> & polygon,
                std::vector<std::array<double, 3>> & scratch);

/**
 * Integrate the tensor Gauss cardinal basis over a Cartesian cell intersected by a closed
 * polyhedron. Triangles must be oriented outward from the solid that the surface encloses
 * (into its cavities), whichever side is selected; all boundary triangles above the cell
 * bottom in its xy column must be supplied, including those entirely above its top.
 * inside=false selects the complementary part of the cell by subtracting the enclosed part
 * from the full cell weights, so the orientation convention does not change with it.
 *
 * For each tensor cardinal product let F=(0,0,l_i(x) l_j(y) H_k(z)), with H_k the integral of
 * l_k from the cell bottom to z clamped at the top. Integrate F.n over the oriented surface.
 * Vertical faces of the cell contribute zero. Clipping the triangles to the column and splitting
 * them at the two z bounds makes the integrations polynomial. With n volume nodes per axis,
 * the face integrand has total degree at most 3n-2; the Duffy Jacobian adds one degree.
 * The output includes epsilon times the fictitious volume; x is the fastest varying index.
 */
std::vector<double> polyhedronMomentWeights(const std::vector<Triangle> & triangles,
                                            const Box3D & box,
                                            const std::vector<double> & nodes,
                                            const std::vector<double> & weights,
                                            const std::vector<double> & face_nodes,
                                            const std::vector<double> & face_weights,
                                            bool inside,
                                            double epsilon);

/**
 * Require nondegenerate simple polygon cycles with pairwise disjoint boundaries.
 * Endpoints are compared exactly, as they come from the nodes of the supplied edge mesh.
 * Nested, disconnected, reversed and arbitrarily numbered cycles are all admissible.
 */
void validateLoops(const std::vector<Segment> & segments);
} // namespace ImmersedPolygonQuadrature
