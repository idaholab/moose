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

#include "ImmersedCutCellQuadrature.h"

#include <array>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace
{
using Vertex = std::array<double, 3>;

/// Area of a planar polygon in the xy plane from the shoelace formula
double
area(const std::vector<Vertex> & polygon)
{
  double twice = 0;
  for (const auto i : libMesh::index_range(polygon))
  {
    const auto & a = polygon[i];
    const auto & b = polygon[(i + 1) % polygon.size()];
    twice += a[0] * b[1] - b[0] * a[1];
  }
  return 0.5 * twice;
}
}

TEST(ImmersedCutCellQuadratureTest, clipTriangle)
{
  // The right triangle with unit legs loses the corner beyond x = 0.5, of area 1/8.
  std::vector<Vertex> polygon = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, scratch;
  ImmersedFacetClipping::clip(polygon, 0, 0.5, false, scratch);
  ASSERT_EQ(polygon.size(), 4u);
  EXPECT_DOUBLE_EQ(area(polygon), 0.375);
  for (const auto & vertex : polygon)
    EXPECT_LE(vertex[0], 0.5);

  // A vertex on the clipping plane is kept once, and the complementary side is empty.
  polygon = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
  ImmersedFacetClipping::clip(polygon, 0, 0.0, true, scratch);
  EXPECT_EQ(polygon.size(), 3u);
  EXPECT_DOUBLE_EQ(area(polygon), 0.5);
  ImmersedFacetClipping::clip(polygon, 0, 1.0, true, scratch);
  EXPECT_EQ(polygon.size(), 1u);
}

TEST(ImmersedCutCellQuadratureTest, gaussCardinal)
{
  // Three-point Gauss nodes on [-1, 1].
  const std::vector<double> nodes = {-std::sqrt(0.6), 0.0, std::sqrt(0.6)};
  const ImmersedPolygonQuadrature::GaussCardinal cardinal(nodes);
  std::vector<double> values(nodes.size());
  for (const auto i : libMesh::index_range(nodes))
  {
    cardinal.evaluate(nodes[i], values);
    for (const auto j : libMesh::index_range(nodes))
      EXPECT_NEAR(values[j], i == j ? 1.0 : 0.0, 1e-15);
  }
  // The cardinal interpolant reproduces a quadratic away from the nodes.
  const double x = 0.3;
  cardinal.evaluate(x, values);
  double interpolant = 0;
  for (const auto i : libMesh::index_range(nodes))
    interpolant += values[i] * (2 * nodes[i] * nodes[i] - nodes[i] + 1);
  EXPECT_NEAR(interpolant, 2 * x * x - x + 1, 1e-14);
}

TEST(ImmersedCutCellQuadratureTest, polyhedronMoments)
{
  using ImmersedPolygonQuadrature::Triangle;
  // The solid below the plane z = 0.3 + 0.2 x + 0.1 y cuts the unit cube. Its top face spans the
  // xy column of the cell and its bottom lies below the cell, so these four triangles are every
  // facet the vertical flux sees; the vertical side faces carry no vertical flux.
  const auto top = [](double x, double y) { return Vertex{x, y, 0.3 + 0.2 * x + 0.1 * y}; };
  const Vertex a = top(-1, -1), b = top(2, -1), c = top(2, 2), d = top(-1, 2);
  const Vertex e = {-1, -1, -1}, f = {2, -1, -1}, g = {2, 2, -1}, h = {-1, 2, -1};
  // Oriented out of the solid: the top counterclockwise seen from above, the bottom clockwise
  const std::vector<Triangle> solid = {{a, b, c}, {a, c, d}, {e, g, f}, {e, h, g}};
  const ImmersedPolygonQuadrature::Box3D box{0, 1, 0, 1, 0, 1};

  // Three Gauss points per direction in the volume; the face rule needs ceil(3 n / 2) = 5
  const std::vector<double> nodes = {-std::sqrt(0.6), 0.0, std::sqrt(0.6)};
  const std::vector<double> weights = {5. / 9, 8. / 9, 5. / 9};
  const double s = std::sqrt(10. / 7), t1 = std::sqrt(5 - 2 * s) / 3, t2 = std::sqrt(5 + 2 * s) / 3;
  const double v1 = (322 + 13 * std::sqrt(70.)) / 900, v2 = (322 - 13 * std::sqrt(70.)) / 900;
  const std::vector<double> face_nodes = {-t2, -t1, 0.0, t1, t2};
  const std::vector<double> face_weights = {v2, v1, 128. / 225, v1, v2};

  // Volume and first moments of the part of the cube below the plane, and of the whole cube
  const std::array<double, 4> below = {0.45, 29. / 120, 7. / 30, 31. / 300};
  const std::array<double, 4> cube = {1, 0.5, 0.5, 0.5};
  for (const bool inside : {true, false})
    for (const double epsilon : {0.0, 0.1})
    {
      const auto fitted = ImmersedPolygonQuadrature::polyhedronMomentWeights(
          solid, box, nodes, weights, face_nodes, face_weights, inside, epsilon);
      ASSERT_EQ(fitted.size(), 27u);
      std::array<double, 4> moments = {};
      for (const auto k : libMesh::make_range(3))
        for (const auto j : libMesh::make_range(3))
          for (const auto i : libMesh::make_range(3))
          {
            // Reference weights on [-1, 1]^3 are eight times the physical ones on the unit cube
            const double w = fitted[i + 3 * (j + 3 * k)] / 8;
            moments[0] += w;
            moments[1] += w * (1 + nodes[i]) / 2;
            moments[2] += w * (1 + nodes[j]) / 2;
            moments[3] += w * (1 + nodes[k]) / 2;
          }
      // The physical side has weight one and the other side epsilon
      for (const auto m : libMesh::make_range(4))
      {
        const double expected = inside ? epsilon * cube[m] + (1 - epsilon) * below[m]
                                       : cube[m] - (1 - epsilon) * below[m];
        EXPECT_NEAR(moments[m], expected, 1e-14);
      }
    }
}
