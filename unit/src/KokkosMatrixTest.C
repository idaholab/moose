//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_KOKKOS_ENABLED

#include "gtest_include.h"

#include "Executioner.h"
#include "FEProblemBase.h"
#include "MooseAppTestUtils.h"
#include "MooseMain.h"
#include "NonlinearSystem.h"

#include "libmesh/nonlinear_implicit_system.h"

#include <array>

TEST(KokkosMatrix, DifferentTargets)
{
  MooseAppTestUtils::Args args(
      {"-i", "files/KokkosAutoScalingTest/scaling.i", "Executioner/automatic_scaling=false"});
  const auto app = Moose::createMooseApp("MooseUnitApp", args.argc(), args.argv());
  app->run();

  auto & problem = app->getExecutioner()->feProblem();
  auto & system = problem.getNonlinearSystem(0);
  const auto & solution = *system.sys().current_local_solution;
  system.sys().matrix->close();
  auto first = system.sys().matrix->zero_clone();
  auto second = system.sys().matrix->zero_clone();

  // Three linear elements on [0, 1] give h = 1/3 and element matrices
  // (1/h) * [1 -1; -1 1]. Check local rows so the test also supports MPI.
  const std::array<std::array<Real, 4>, 4> expected = {
      {{3, -3, 0, 0}, {-3, 6, -3, 0}, {0, -3, 6, -3}, {0, 0, -3, 3}}};
  const auto check = [&expected](const libMesh::SparseMatrix<Number> & matrix)
  {
    for (const auto i : make_range(matrix.row_start(), matrix.row_stop()))
      for (const auto j : make_range(matrix.n()))
        // Allow roundoff in quadrature integration of the linear basis gradients.
        EXPECT_NEAR(matrix(i, j), expected[i][j], 1e-12);
  };

  // Exercise reuse, a different target, and returning to the original target.
  problem.computeJacobian(solution, *first, 0);
  check(*first);
  problem.computeJacobian(solution, *first, 0);
  check(*first);
  problem.computeJacobian(solution, *second, 0);
  check(*first);
  check(*second);
  problem.computeJacobian(solution, *first, 0);
  check(*first);
  check(*second);
}

#endif // MOOSE_KOKKOS_ENABLED
