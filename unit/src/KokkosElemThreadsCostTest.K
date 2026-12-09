//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "gtest_include.h"

#include "KokkosDispatcher.h"

using Moose::Kokkos::ElemThreadsCost;
using Moose::Kokkos::TeamLaunch;

namespace
{
/// Number of threads of a warp
constexpr unsigned int warp = 32;

/**
 * Get a launch of a number of elements per team and element threads over a number of elements
 */
TeamLaunch
launch(const unsigned int team_elems, const unsigned int elem_threads, const unsigned int n_elems)
{
  TeamLaunch launch;
  launch.team_size = team_elems * elem_threads;
  launch.elem_threads = elem_threads;
  launch.league_size = (n_elems + team_elems - 1) / team_elems;
  return launch;
}
}

TEST(KokkosElemThreadsCostTest, StageWarpRounds)
{
  using Moose::Kokkos::stageWarpRounds;

  // QUAD4, 8 elements of 4 element threads: one warp, one item per thread
  EXPECT_EQ(stageWarpRounds(32, 4, warp, 4), 1);
  // 8 elements of 5 element threads, 16 items: warp 0 holds threads 0-31, warp 1 threads 32-39.
  // Both hold rank 0 of an element, so each runs ceil(16 / 5) = 4 rounds.
  EXPECT_EQ(stageWarpRounds(40, 5, warp, 16), 8);
  // HEX27, 7 elements of 27 element threads, 729 entries: every warp of 32 holds rank 0 of an
  // element, so each of the 6 warps runs 729 / 27 = 27 rounds
  EXPECT_EQ(stageWarpRounds(189, 27, warp, 729), 162);
  // One element of 64 element threads, 729 entries: warp 0 starts at rank 0 and runs
  // ceil(729 / 64) = 12 rounds. Warp 1 starts at rank 32 and runs ceil(697 / 64) = 11.
  EXPECT_EQ(stageWarpRounds(64, 64, warp, 729), 23);
  // The same with 27 items: warp 1 starts at rank 32 and has no item
  EXPECT_EQ(stageWarpRounds(64, 64, warp, 27), 1);
  // One element of 128 element threads, 729 entries: the warps start at ranks 0, 32, 64, 96 and
  // run ceil(729 / 128) = 6, ceil(697 / 128) = 6, ceil(665 / 128) = 6, ceil(633 / 128) = 5
  EXPECT_EQ(stageWarpRounds(128, 128, warp, 729), 23);
}

TEST(KokkosElemThreadsCostTest, HEX27Jacobian)
{
  // HEX27 Jacobian of one chunk with three stage loops: 27 items, then 27 x 27, then 27 x 27
  const std::vector<unsigned int> items{27, 729, 729};
  constexpr unsigned int n_elems = 32768;

  // 7 x 27 with 1 resident team: 6 + 162 + 162 = 330 rounds per team over 4682 teams. Busy:
  // 1 x 7 x min(27, 729) = 189.
  // 1 x 64 with 8 resident teams: 1 + 23 + 23 = 47 rounds per team over 32768 teams. Busy:
  // 8 x 64 = 512.
  // 1 x 128 with 4 resident teams: 47 rounds per team as well. Busy: 4 x 128 = 512.
  // 1 x 27 with 8 resident teams: one warp of 27 threads, 1 + 27 + 27 = 55 rounds per team.
  // Busy: 8 x 27 = 216.
  const std::vector<std::pair<TeamLaunch, unsigned int>> launches{{launch(7, 27, n_elems), 1},
                                                                  {launch(1, 64, n_elems), 8},
                                                                  {launch(1, 128, n_elems), 4},
                                                                  {launch(1, 27, n_elems), 8}};
  const std::size_t rounds[] = {330 * 4682, 47 * n_elems, 47 * n_elems, 55 * n_elems};
  const std::size_t busy[] = {189, 512, 512, 216};

  std::vector<ElemThreadsCost> costs;
  for (const auto k : index_range(launches))
  {
    const auto cost =
        Moose::Kokkos::elemThreadsCost(launches[k].first, launches[k].second, items, warp);
    EXPECT_EQ(cost.rounds, rounds[k]) << "launch " << k;
    EXPECT_EQ(cost.busy, busy[k]) << "launch " << k;
    costs.push_back(cost);
  }

  // 1 x 64 and 1 x 128 have equal costs and dominate the others, so both are kept
  EXPECT_EQ(Moose::Kokkos::paretoElemThreadsCosts(costs), (std::vector<std::size_t>{1, 2}));
}

TEST(KokkosElemThreadsCostTest, HEX27Residual)
{
  // HEX27 residual with one stage loop of 27 items. Element threads beyond the items idle, so the
  // busy threads count min(element threads, 27) per element.
  const std::vector<unsigned int> items{27};
  constexpr unsigned int n_elems = 32768;

  // 1 x 27 with 32 resident teams: 1 round per team, busy 32 x 27 = 864.
  // 1 x 64 with 18 resident teams: warp 1 starts at rank 32 and idles, so 1 round per team. Busy:
  // 18 x 27 = 486.
  const auto a = Moose::Kokkos::elemThreadsCost(launch(1, 27, n_elems), 32, items, warp);
  const auto b = Moose::Kokkos::elemThreadsCost(launch(1, 64, n_elems), 18, items, warp);
  EXPECT_EQ(a.rounds, n_elems);
  EXPECT_EQ(a.busy, 864);
  EXPECT_EQ(b.rounds, n_elems);
  EXPECT_EQ(b.busy, 486);
  EXPECT_EQ(Moose::Kokkos::paretoElemThreadsCosts({a, b}), (std::vector<std::size_t>{0}));
}

TEST(KokkosElemThreadsCostTest, HEX8Jacobian)
{
  // HEX8 Jacobian of one chunk with three stage loops: 8 items, then 8 x 8, then 8 x 8
  const std::vector<unsigned int> items{8, 64, 64};
  constexpr unsigned int n_elems = 1200;

  // 12 x 8: 3 warps, each of 4 whole elements, run 1 + 8 + 8 rounds, so 51 per team over 100
  // teams. With 5 resident teams, busy 5 x 12 x 8 = 480.
  // 12 x 13: 5 warps, each holding rank 0 of an element, run 1 + 5 + 5 rounds, so 55 per team
  // over 100 teams. With 3 resident teams, busy 3 x 12 x 13 = 468. With 4, busy 624.
  const auto a = Moose::Kokkos::elemThreadsCost(launch(12, 8, n_elems), 5, items, warp);
  const auto b = Moose::Kokkos::elemThreadsCost(launch(12, 13, n_elems), 3, items, warp);
  const auto c = Moose::Kokkos::elemThreadsCost(launch(12, 13, n_elems), 4, items, warp);
  EXPECT_EQ(a.rounds, 5100);
  EXPECT_EQ(a.busy, 480);
  EXPECT_EQ(b.rounds, 5500);
  EXPECT_EQ(b.busy, 468);
  EXPECT_EQ(c.busy, 624);

  // 12 x 8 dominates 12 x 13 at 3 resident teams, and neither dominates at 4
  EXPECT_EQ(Moose::Kokkos::paretoElemThreadsCosts({a, b}), (std::vector<std::size_t>{0}));
  EXPECT_EQ(Moose::Kokkos::paretoElemThreadsCosts({a, c}), (std::vector<std::size_t>{0, 1}));
}

TEST(KokkosElemThreadsCostTest, QUAD4Jacobian)
{
  // QUAD4 precompute Jacobian of one chunk: 4 quadrature points, 4 x 4 entries
  const std::vector<unsigned int> items{4, 16};
  constexpr unsigned int n_elems = 800;

  // 8 x 4: one warp runs 1 + 4 rounds over 100 teams. With 24 resident teams, busy 24 x 8 x 4 =
  // 768.
  // 8 x 5: warps of threads 0-31 and 32-39 run 1 + 4 rounds each, so 10 per team. With 24 resident
  // teams, busy 24 x 8 x 5 = 960.
  // 8 x 16: 4 warps run 1 + 1 rounds each, so 8 per team. With 6 resident teams, busy 6 x 8 x 16 =
  // 768, which ties 8 x 4 at more rounds.
  const auto a = Moose::Kokkos::elemThreadsCost(launch(8, 4, n_elems), 24, items, warp);
  const auto b = Moose::Kokkos::elemThreadsCost(launch(8, 5, n_elems), 24, items, warp);
  const auto c = Moose::Kokkos::elemThreadsCost(launch(8, 16, n_elems), 6, items, warp);
  EXPECT_EQ(a.rounds, 500);
  EXPECT_EQ(a.busy, 768);
  EXPECT_EQ(b.rounds, 1000);
  EXPECT_EQ(b.busy, 960);
  EXPECT_EQ(c.rounds, 800);
  EXPECT_EQ(c.busy, 768);
  EXPECT_EQ(Moose::Kokkos::paretoElemThreadsCosts({a, b, c}), (std::vector<std::size_t>{0, 1}));
}
