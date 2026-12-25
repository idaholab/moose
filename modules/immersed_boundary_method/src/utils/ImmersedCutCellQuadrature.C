//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ImmersedCutCellQuadrature.h"
#include "predicates.h"

#include <map>
#include <numeric>
#include <string>
#include <tuple>

namespace ImmersedPolygonQuadrature
{
GaussCardinal::GaussCardinal(const std::vector<double> & nodes)
  : _nodes(nodes), _inverse(nodes.size(), 1)
{
  for (const auto i : libMesh::index_range(nodes))
    for (const auto j : libMesh::index_range(nodes))
      if (i != j)
        _inverse[i] /= nodes[i] - nodes[j];
}

void
GaussCardinal::evaluate(double x, std::vector<double> & values) const
{
  double left = 1.0;
  for (const auto i : libMesh::index_range(_nodes))
  {
    values[i] = left * _inverse[i];
    left *= x - _nodes[i];
  }
  double right = 1.0;
  for (std::size_t i = _nodes.size(); i-- > 0;)
  {
    values[i] *= right;
    right *= x - _nodes[i];
  }
}

// The fitted weight of each Gauss point is the integral of its own cardinal product over the cut.
std::vector<double>
momentWeights(const std::vector<Segment> & segments,
              const Box & box,
              const std::vector<double> & nodes,
              const std::vector<double> & weights,
              bool inside,
              double epsilon)
{
  const std::size_t n = nodes.size();
  if (!n || weights.size() != n)
    throw std::invalid_argument("Expected a nonempty one dimensional Gauss rule");

  const GaussCardinal cardinal(nodes);
  std::vector<double> lx(n), ly(n), result(n * n);
  for (const auto j : libMesh::make_range(n))
    for (const auto i : libMesh::make_range(n))
      result[j * n + i] = epsilon * weights[j] * weights[i];

  double previous_x = std::numeric_limits<double>::quiet_NaN();
  integrate(
      segments,
      box,
      nodes,
      weights,
      [&](double x, double y, double w)
      {
        if (x != previous_x)
        {
          cardinal.evaluate(x, lx);
          previous_x = x;
        }
        cardinal.evaluate(y, ly);
        for (const auto j : libMesh::make_range(n))
        {
          const double wy = (1.0 - epsilon) * w * ly[j];
          for (const auto i : libMesh::make_range(n))
            result[j * n + i] += wy * lx[i];
        }
      },
      inside);
  return result;
}

void
clipColumn(std::vector<std::array<double, 3>> & polygon,
           std::vector<std::array<double, 3>> & scratch)
{
  for (unsigned int d : {0u, 1u})
  {
    ImmersedFacetClipping::clip(polygon, d, -1.0, true, scratch);
    ImmersedFacetClipping::clip(polygon, d, 1.0, false, scratch);
  }
}

std::vector<double>
polyhedronMomentWeights(const std::vector<Triangle> & triangles,
                        const Box3D & box,
                        const std::vector<double> & nodes,
                        const std::vector<double> & weights,
                        const std::vector<double> & face_nodes,
                        const std::vector<double> & face_weights,
                        bool inside,
                        double epsilon)
{
  const std::size_t n = nodes.size(), m = face_nodes.size();
  if (!n || weights.size() != n || face_weights.size() != m || 2 * m < 3 * n)
    throw std::invalid_argument("Polyhedron quadrature requires matching Gauss rules and at least "
                                "ceil(3n/2) face points per direction");
  if (!(box.xmin < box.xmax && box.ymin < box.ymax && box.zmin < box.zmax))
    throw std::invalid_argument("Polyhedron quadrature requires a positive volume cell");

  const GaussCardinal cardinal(nodes);
  std::vector<double> result(n * n * n), lx(n), ly(n), hz(n), lz(n), xy(n * n);
  const double multiplier = (inside ? 1.0 : -1.0) * (1.0 - epsilon);
  for (const auto k : libMesh::make_range(n))
    for (const auto j : libMesh::make_range(n))
      for (const auto i : libMesh::make_range(n))
        result[i + n * (j + n * k)] =
            (inside ? epsilon : 1.0) * weights[i] * weights[j] * weights[k];
  if (epsilon == 1.0)
    return result;

  using Point3 = std::array<double, 3>;
  using Polygon = std::vector<Point3>;
  const auto primitive = [&](double z)
  {
    const double half = (1.0 + std::clamp(z, -1., 1.)) / 2.0;
    std::fill(hz.begin(), hz.end(), 0.0);
    for (const auto q : libMesh::make_range(n))
    {
      cardinal.evaluate(-1.0 + half * (1.0 + nodes[q]), lz);
      for (const auto k : libMesh::make_range(n))
        hz[k] += half * weights[q] * lz[k];
    }
  };
  const auto accumulate = [&](const Polygon & polygon, bool saturated)
  {
    for (const auto it : libMesh::make_range(std::size_t(2), polygon.size()))
    {
      const auto & a = polygon[0];
      const auto & b = polygon[it - 1];
      const auto & c = polygon[it];
      const double det = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
      if (!det)
        continue;
      // Above the cell (and on horizontal facets) the z primitive is constant.
      // Integrate only an xy matrix on that face, then apply one tensor product.
      const bool fixed_z = saturated || (a[2] == b[2] && b[2] == c[2]);
      if (fixed_z)
      {
        if (saturated)
          hz = weights;
        else
          primitive(a[2]);
        std::fill(xy.begin(), xy.end(), 0.0);
      }
      for (const auto qu : libMesh::make_range(m))
        for (const auto qv : libMesh::make_range(m))
        {
          const double u = (1.0 + face_nodes[qu]) / 2.0;
          const double v = (1.0 - u) * (1.0 + face_nodes[qv]) / 2.0;
          const auto coord = [&](std::size_t d)
          { return a[d] + u * (b[d] - a[d]) + v * (c[d] - a[d]); };
          cardinal.evaluate(coord(0), lx);
          cardinal.evaluate(coord(1), ly);
          const double w = multiplier * det * (1.0 - u) * face_weights[qu] * face_weights[qv] / 4.0;
          if (fixed_z)
          {
            for (const auto j : libMesh::make_range(n))
              for (const auto i : libMesh::make_range(n))
                xy[j * n + i] += w * ly[j] * lx[i];
          }
          else
          {
            primitive(coord(2));
            for (const auto k : libMesh::make_range(n))
              for (const auto j : libMesh::make_range(n))
              {
                const double yz = w * ly[j] * hz[k];
                for (const auto i : libMesh::make_range(n))
                  result[i + n * (j + n * k)] += lx[i] * yz;
              }
          }
        }
      if (fixed_z)
        for (const auto k : libMesh::make_range(n))
          for (const auto ij : libMesh::make_range(n * n))
            result[ij + n * n * k] += hz[k] * xy[ij];
    }
  };

  Polygon p, above, scratch;
  for (const auto & triangle : triangles)
  {
    if (std::max({triangle.a[2], triangle.b[2], triangle.c[2]}) <= box.zmin)
      continue;
    p = {box.reference(triangle.a), box.reference(triangle.b), box.reference(triangle.c)};
    clipColumn(p, scratch);
    ImmersedFacetClipping::clip(p, 2, -1.0, true, scratch);
    if (p.size() < 3)
      continue;
    const auto extremum = std::minmax_element(
        p.begin(), p.end(), [](const auto & a, const auto & b) { return a[2] < b[2]; });
    if ((*extremum.first)[2] >= 1.0)
      accumulate(p, true);
    else
    {
      if ((*extremum.second)[2] > 1.0)
      {
        above = p;
        ImmersedFacetClipping::clip(above, 2, 1.0, true, scratch);
        accumulate(above, true);
        ImmersedFacetClipping::clip(p, 2, 1.0, false, scratch);
      }
      accumulate(p, false);
    }
  }
  return result;
}

// Check the topology of the planar loops before integrating them.
namespace detail
{
using Vertex = std::array<double, 2>;

struct TopologyEdge
{
  Vertex a, b;
  double ymin, ymax;
};

// Called only for overlapping (closed) edge boxes.
bool
invalidContact(const TopologyEdge & e, const TopologyEdge & f)
{
  const auto orient = [](const Vertex & a, const Vertex & b, const Vertex & c)
  { return moose_orient2d(a.data(), b.data(), c.data()); };
  const double c0 = orient(e.a, e.b, f.a);
  const double c1 = orient(e.a, e.b, f.b);
  if (e.a == f.a || e.a == f.b || e.b == f.a || e.b == f.b)
  {
    if (c0 || c1)
      return false; // Adjacent edges of a loop meet at their shared vertex.
    const unsigned int axis = e.a[0] == e.b[0] ? 1 : 0;
    return std::max(std::min(e.a[axis], e.b[axis]), std::min(f.a[axis], f.b[axis])) <
           std::min(std::max(e.a[axis], e.b[axis]), std::max(f.a[axis], f.b[axis]));
  }
  const auto same_side = [](double x, double y) { return (x > 0 && y > 0) || (x < 0 && y < 0); };
  return !same_side(c0, c1) && !same_side(orient(f.a, f.b, e.a), orient(f.a, f.b, e.b));
}
} // namespace detail

void
validateLoops(const std::vector<Segment> & segments)
{
  if (segments.empty())
    throw std::invalid_argument("Polygon quadrature requires at least one closed edge loop");
  Moose::initPredicates();

  std::vector<detail::TopologyEdge> edges;
  std::map<detail::Vertex, unsigned int> degree;
  // Start events sort before end events at the same x, including for vertical edges.
  std::vector<std::tuple<double, bool, std::size_t>> events;
  for (const auto & s : segments)
  {
    if (!(std::isfinite(s.x0) && std::isfinite(s.y0) && std::isfinite(s.x1) && std::isfinite(s.y1)))
      throw std::invalid_argument("Polygon edge has a nonfinite coordinate");
    const detail::Vertex a{s.x0, s.y0}, b{s.x1, s.y1};
    if (a == b)
      throw std::invalid_argument("Polygon edge has zero length");
    ++degree[a];
    ++degree[b];
    events.emplace_back(std::min(s.x0, s.x1), false, edges.size());
    events.emplace_back(std::max(s.x0, s.x1), true, edges.size());
    edges.push_back({a, b, std::min(s.y0, s.y1), std::max(s.y0, s.y1)});
  }
  for (const auto & item : degree)
    if (item.second != 2)
      throw std::invalid_argument("Polygon has an open or branching vertex (degree " +
                                  std::to_string(item.second) +
                                  "); expected closed disjoint loops");

  std::sort(events.begin(), events.end());
  std::vector<std::size_t> by_y(edges.size()), rank(edges.size());
  std::iota(by_y.begin(), by_y.end(), 0);
  std::sort(
      by_y.begin(), by_y.end(), [&](auto i, auto j) { return edges[i].ymin < edges[j].ymin; });
  for (const auto i : libMesh::index_range(by_y))
    rank[by_y[i]] = i;

  // Sweep in x. The tree over sorted lower y bounds holds the highest active upper
  // y bound in each subtree. Thus separated boxes are skipped in both dimensions.
  std::size_t leaves = 1;
  while (leaves < edges.size())
    leaves *= 2;
  const double inactive = -std::numeric_limits<double>::infinity();
  std::vector<double> max_y(2 * leaves, inactive);
  for (const auto & event : events)
  {
    const auto i = std::get<2>(event);
    const auto & current = edges[i];
    const bool ending = std::get<1>(event);
    if (!ending)
    {
      const auto visit =
          [&](const auto & self, std::size_t node, std::size_t lo, std::size_t hi) -> void
      {
        if (lo >= by_y.size() || edges[by_y[lo]].ymin > current.ymax || max_y[node] < current.ymin)
          return;
        if (hi - lo == 1)
        {
          if (detail::invalidContact(current, edges[by_y[lo]]))
            throw std::invalid_argument("Polygon edges " + std::to_string(i) + " and " +
                                        std::to_string(by_y[lo]) + " intersect, touch or overlap");
          return;
        }
        const auto mid = lo + (hi - lo) / 2;
        self(self, node * 2, lo, mid);
        self(self, node * 2 + 1, mid, hi);
      };
      visit(visit, 1, 0, leaves);
    }

    std::size_t node = leaves + rank[i];
    max_y[node] = ending ? inactive : current.ymax;
    while (node > 1)
    {
      node /= 2;
      max_y[node] = std::max(max_y[2 * node], max_y[2 * node + 1]);
    }
  }
}
} // namespace ImmersedPolygonQuadrature
