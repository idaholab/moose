//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "gtest/gtest.h"

#include "MooseMain.h"
#include "MooseUnitUtils.h"
#include "ActionWarehouse.h"
#include "QuadSubChannelMesh.h"
#include "TriSubChannelMesh.h"

#include <set>

namespace
{
/// Tolerance on positions [m]; the core shifts the assembly coordinates by sums of a few pitches
const Real tol = 1e-12;

/**
 * Build the core of files/CoreMeshTest/<input> with --mesh-only and return the application, which
 * owns the subchannel mesh
 */
std::shared_ptr<MooseApp>
buildCore(const std::string & input)
{
  const Moose::UnitUtils::ScopedTestDirectory test_directory({"files/CoreMeshTest/" + input});
  std::vector<std::string> args = {
      "unit", "-i", (test_directory.path() / input).string(), "--mesh-only"};
  std::vector<char *> argv;
  for (auto & arg : args)
    argv.push_back(arg.data());
  auto app = Moose::createMooseApp("SubChannelApp", argv.size(), argv.data());
  app->run();
  return app;
}

/**
 * Check the per-assembly lookups of a two-assembly core whose assembly 0 has a duct and whose
 * assembly 1 does not
 */
void
checkCore(const SubChannelMesh & mesh, const std::vector<Point> & centers)
{
  ASSERT_EQ(mesh.getNumAssemblies(), centers.size());

  const auto & mesh_base = mesh.getMesh();
  std::vector<std::set<const Node *>> channel_nodes(centers.size());
  for (const auto k : index_range(centers))
  {
    const auto & a = mesh.assemblyData(k);
    EXPECT_NEAR(a.center(0), centers[k](0), tol);
    EXPECT_NEAR(a.center(1), centers[k](1), tol);
    EXPECT_GT(mesh.getAssemblyWettedPerimeter(k), 0.0);

    const auto & z_grid = mesh.getZGrid(k);
    for (const auto i_ch : make_range(mesh.getNumOfChannels(k)))
      for (const auto iz : index_range(z_grid))
      {
        // The record points at the copy of the node in the core, at the assembly's position
        const Node * const node = mesh.getChannelNode(i_ch, iz, k);
        EXPECT_EQ(mesh_base.query_node_ptr(node->id()), node);
        EXPECT_NEAR((*node)(0), a.center(0) + a.subchannel_position[i_ch][0], tol);
        EXPECT_NEAR((*node)(1), a.center(1) + a.subchannel_position[i_ch][1], tol);
        EXPECT_NEAR((*node)(2), z_grid[iz], tol);
        EXPECT_EQ(mesh.getZIndex(*node, k), iz);
        EXPECT_EQ(mesh.channelIndex(*node, k), i_ch);
        EXPECT_EQ(mesh.getSubchannelIndexFromPoint(*node, k), i_ch);
        channel_nodes[k].insert(node);
      }

    for (const auto i_pin : make_range(mesh.getNumOfPins(k)))
      for (const auto iz : index_range(z_grid))
      {
        const Node * const node = mesh.getPinNode(i_pin, iz, k);
        EXPECT_EQ(mesh_base.query_node_ptr(node->id()), node);
        EXPECT_NEAR((*node)(2), z_grid[iz], tol);
        EXPECT_EQ(mesh.getPinIndexFromPoint(*node, k), i_pin);
      }

    // The distance between the centers of the two channels of each gap, from the core's nodes
    for (const auto i_gap : make_range(mesh.getNumOfGapsPerLayer(k)))
    {
      const auto & [i_ch, j_ch] = mesh.getGapChannels(i_gap, k);
      const Point d = *mesh.getChannelNode(i_ch, 0, k) - *mesh.getChannelNode(j_ch, 0, k);
      EXPECT_NEAR(mesh.getGapCenterDistance(i_gap, k), std::hypot(d(0), d(1)), tol);
    }
  }

  // The assemblies do not share nodes
  for (const auto * const node : channel_nodes[1])
    EXPECT_EQ(channel_nodes[0].count(node), 0u);

  // Only assembly 0 has a duct, and its duct nodes map to channel nodes of assembly 0 at the same
  // height
  EXPECT_TRUE(mesh.ductMeshExist(0));
  EXPECT_FALSE(mesh.ductMeshExist(1));
  for (Node * const duct_node : mesh.getDuctNodes(0))
  {
    const Node * const channel_node = mesh.getChannelNodeFromDuct(duct_node);
    ASSERT_NE(channel_node, nullptr);
    EXPECT_EQ(channel_nodes[0].count(channel_node), 1u);
    EXPECT_NEAR((*channel_node)(2), (*duct_node)(2), tol);
  }

  // The axial cell containing a height and the weight within it, on the grid {0, 0.5, 1} m of
  // every assembly
  const std::vector<std::pair<Real, std::pair<unsigned int, Real>>> heights = {
      {-1.0, {0, 0.0}}, {0.0, {0, 0.0}}, {0.25, {0, 0.5}}, {0.5, {1, 0.0}}, {1.0, {1, 1.0}}};
  for (const auto k : index_range(centers))
    for (const auto & [z, expected] : heights)
    {
      const auto [iz, w] = mesh.getAxialInterpolation(z, k);
      EXPECT_EQ(iz, expected.first) << "assembly " << k << ", z = " << z;
      EXPECT_NEAR(w, expected.second, tol) << "assembly " << k << ", z = " << z;
    }
}
}

TEST(CoreMeshTest, quadCore)
{
  const auto app = buildCore("quad_core.i");
  const auto & mesh = dynamic_cast<const QuadSubChannelMesh &>(*app->actionWarehouse().mesh());
  // pattern '0 1' at a 0.6 m assembly pitch, centered on the origin
  checkCore(mesh, {Point(-0.3, 0, 0), Point(0.3, 0, 0)});
}

TEST(CoreMeshTest, triCore)
{
  const auto app = buildCore("tri_core.i");
  const auto & mesh = dynamic_cast<const TriSubChannelMesh &>(*app->actionWarehouse().mesh());
  // the center and the next position of the middle row at a 0.52 m assembly pitch
  checkCore(mesh, {Point(0, 0, 0), Point(0, 0.52, 0)});
}
