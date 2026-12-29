//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ImmersedMeshGeometry.h"
#include "KDTree.h"
#include "PointInSurfaceCheckInterface.h"
#include "SurfaceElementSet.h"
#include "SurfaceElement.h"
#include "GeometryUtils.h"

#include "libmesh/elem.h"

#include <algorithm>
#include <cmath>

namespace ImmersedFacetGeometry
{
Real
maxRadius(const SurfaceElementSet & surface)
{
  const auto & facets = surface.elements();
  const auto & centers = surface.centroids();
  Real max_radius = 0;
  for (const auto i : index_range(facets))
  {
    const auto box = facets[i]->elem().loose_bounding_box();
    Point reach;
    for (const auto d : make_range(LIBMESH_DIM))
      reach(d) = std::max(centers[i](d) - box.min()(d), box.max()(d) - centers[i](d));
    max_radius = std::max(max_radius, reach.norm());
  }
  return max_radius;
}

std::vector<RealVectorValue>
outwardNormals(const SurfaceElementSet & surface,
               const PointInSurfaceCheckInterface & in_out,
               bool domain_inside,
               Real orientation_offset,
               KDTree & facet_tree,
               Real max_radius)
{
  const auto & facets = surface.elements();
  const auto & centers = surface.centroids();
  std::vector<nanoflann::ResultItem<std::size_t, Real>> neighbors;
  std::vector<RealVectorValue> normals;
  normals.reserve(facets.size());
  for (const auto facet : index_range(facets))
  {
    const auto & surface_elem = facets[facet];
    const Elem & selem = surface_elem->elem();
    // Point the normal out of the physical domain, whatever the surface element orientation
    RealVectorValue normal = surface_elem->normal();
    const Point & center = centers[facet];
    Real offset = orientation_offset * selem.hmax();
    // Opposite classifications can both be reversed if each probe crosses another sheet.
    // Stay within half the distance to every other facet. A facet within twice the desired
    // offset has its centroid within max_radius plus that distance.
    facet_tree.radiusSearch(center, max_radius + 2 * offset, neighbors);
    for (const auto & neighbor : neighbors)
    {
      if (neighbor.first == facet)
        continue;
      const auto & other = facets[neighbor.first]->elem();
      const Real distance_sq =
          other.type() == EDGE2
              ? geom_utils::pointSegmentDistanceSq(center, other.point(0), other.point(1))
              : geom_utils::pointTriangleDistanceSq(
                    center, other.point(0), other.point(1), other.point(2));
      offset = std::min(offset, std::sqrt(distance_sq) / 2);
    }
    while (true)
    {
      const Point plus = center + offset * normal;
      const Point minus = center - offset * normal;
      if (plus == center || minus == center)
        mooseError("Cannot distinguish the two sides of the immersed facet at ", center, ".");
      const auto plus_side = in_out.sideness(plus);
      const auto minus_side = in_out.sideness(minus);
      if (plus_side == SurfaceGeometry::SurfaceSide::ON ||
          minus_side == SurfaceGeometry::SurfaceSide::ON)
        mooseError("The classifier cannot resolve the immersed facet at ",
                   center,
                   " within the clearance to other facets. Check the classifier tolerance.");
      if (plus_side != minus_side)
      {
        if ((plus_side == SurfaceGeometry::SurfaceSide::INSIDE) == domain_inside)
          normal = -normal;
        break;
      }
      offset *= 0.5;
    }

    normals.push_back(normal);
  }

  return normals;
}
} // namespace ImmersedFacetGeometry

namespace ImmersedCartesianGrid
{
std::pair<unsigned int, Real>
referenceEdge(const libMesh::Elem & elem, unsigned int ref)
{
  constexpr unsigned int next[] = {1, 3, 4};
  const auto edge = elem.point(next[ref]) - elem.point(0);
  unsigned int axis = 0;
  for (const auto d : make_range(1u, static_cast<unsigned int>(elem.dim())))
    if (std::abs(edge(d)) > std::abs(edge(axis)))
      axis = d;
  return {axis, edge(axis)};
}

// Check the map, including its quadratic control nodes and rational weights.
// The local reference axes may be permuted or reversed.
std::optional<libMesh::BoundingBox>
bounds(const libMesh::Elem & elem)
{
  using namespace libMesh;
  const auto dim = elem.dim();
  if (elem.type() != QUAD4 && elem.type() != QUAD9 && elem.type() != HEX8 && elem.type() != HEX27)
    return std::nullopt;
  const Point & a = elem.point(0);
  const Point & c = elem.point(dim == 2 ? 2 : 6);
  unsigned int axis[3]{};
  Real length[3]{}, smallest = std::numeric_limits<Real>::max();
  unsigned int used = 0;
  for (const auto k : make_range(dim))
  {
    std::tie(axis[k], length[k]) = referenceEdge(elem, k);
    const auto bit = 1u << axis[k];
    if ((used & bit) || length[k] == 0)
      return std::nullopt;
    used |= bit;
    smallest = std::min(smallest, std::abs(length[k]));
  }
  const bool rational = elem.mapping_type() == RATIONAL_BERNSTEIN_MAP;
  if (!rational && elem.mapping_type() != LAGRANGE_MAP)
    return std::nullopt;
  const auto w = rational ? elem.node_ref(0).get_extra_datum<Real>(elem.mapping_data()) : 1.;
  if (!(w > 0) || !std::isfinite(w))
    return std::nullopt;

  for (const auto n : make_range(elem.n_nodes()))
  {
    if (rational && elem.node_ref(n).get_extra_datum<Real>(elem.mapping_data()) != w)
      return std::nullopt;
    const Point ref = elem.master_point(n);
    Point expected = a;
    for (const auto k : make_range(dim))
      expected(axis[k]) += (1 + ref(k)) * length[k] / 2;
    for (const auto d : make_range(LIBMESH_DIM))
    {
      // Coordinate scaled roundoff, bounded by the cell size on grids with a large offset.
      const Real tol =
          std::min(32 * std::numeric_limits<Real>::epsilon() *
                       std::max({std::abs(a(d)), std::abs(c(d)), std::abs(c(d) - a(d))}),
                   1e-10 * smallest);
      if (!(std::abs(elem.point(n)(d) - expected(d)) <= tol))
        return std::nullopt;
    }
  }
  Point lo = a, hi = a;
  for (const auto k : make_range(dim))
  {
    const auto d = axis[k];
    // Define each face coordinate from the same shared vertices on either side.
    for (int sign : {-1, 1})
    {
      Real low = std::numeric_limits<Real>::max(), high = std::numeric_limits<Real>::lowest();
      for (const auto n : make_range(elem.n_vertices()))
        if (elem.master_point(n)(k) == sign)
        {
          low = std::min(low, elem.point(n)(d));
          high = std::max(high, elem.point(n)(d));
        }
      (sign * length[k] < 0 ? lo : hi)(d) = low + (high - low) / 2;
    }
  }
  return BoundingBox(lo, hi);
}

std::optional<libMesh::BoundingBox>
rectangle(const libMesh::Elem & elem)
{
  return elem.dim() == 2 ? bounds(elem) : std::nullopt;
}

std::optional<libMesh::BoundingBox>
box3D(const libMesh::Elem & elem)
{
  return elem.dim() == 3 ? bounds(elem) : std::nullopt;
}
} // namespace ImmersedCartesianGrid

ImmersedGaussGrid::LineRule
ImmersedGaussGrid::lineRule(unsigned int n)
{
  libMesh::QGauss line(1, static_cast<libMesh::Order>(2 * n - 1));
  line.init(libMesh::EDGE2);
  std::vector<Real> abscissae;
  for (const auto & p : line.get_points())
    abscissae.push_back(p(0));
  if (abscissae.size() != n)
    mooseError("Could not reconstruct the tensor Gauss volume rule.");
  return {std::move(abscissae), line.get_weights()};
}

ImmersedGaussGrid::ImmersedGaussGrid(const libMesh::Elem & elem, const libMesh::QBase & rule)
  : _rule(rule)
{
  const auto dim = elem.dim();
  const auto nq = rule.n_points();
  const auto n = static_cast<unsigned int>(std::lround(dim == 2 ? std::sqrt(nq) : std::cbrt(nq)));
  if (!n || (dim == 2 ? n * n : n * n * n) != nq || rule.type() != libMesh::QGAUSS)
    mooseError("Moment integration requires a tensor GAUSS volume rule.");

  std::tie(nodes, weights) = lineRule(n);
  // The checked Cartesian map may permute or reverse its reference axes.
  for (const auto ref : make_range(dim))
  {
    const auto [physical, length] = ImmersedCartesianGrid::referenceEdge(elem, ref);
    _axis[physical] = ref;
    _sign[physical] = length > 0 ? 1 : -1;
  }
  for (const auto & p : rule.get_points())
  {
    unsigned int index = 0;
    for (unsigned int d = dim; d-- > 0;)
    {
      const auto r = _sign[d] * p(_axis[d]);
      const auto it =
          std::min_element(nodes.begin(),
                           nodes.end(),
                           [r](Real a, Real b) { return std::abs(a - r) < std::abs(b - r); });
      if (std::abs(*it - r) > 128 * std::numeric_limits<Real>::epsilon())
        mooseError("Unexpected tensor Gauss abscissa in cut volume integration.");
      index = index * n + std::distance(nodes.begin(), it);
    }
    _indices.push_back(index);
  }
}

libMesh::Point
ImmersedGaussGrid::referencePoint(double x, double y, double z) const
{
  const double physical[] = {x, y, z};
  libMesh::Point point;
  for (const auto d : make_range(_rule.get_dim()))
    point(_axis[d]) = _sign[d] * physical[d];
  return point;
}

void
ImmersedGaussGrid::multipliers(const std::vector<Real> & fitted, std::vector<Real> & alpha) const
{
  if (!_rule.allow_rules_with_negative_weights &&
      std::any_of(fitted.begin(), fitted.end(), [](Real w) { return w < 0; }))
    mooseError("The fitted moment rule requires negative weights on this cut, but "
               "allow_negative_qweights is false.");
  for (const auto qp : index_range(_indices))
    alpha[qp] = fitted[_indices[qp]] / _rule.get_weights()[qp];
}
