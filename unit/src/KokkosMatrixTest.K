//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "gtest_include.h"

#include "Executioner.h"
#include "FEProblemBase.h"
#include "KokkosFESystem.h"
#include "MooseAppTestUtils.h"
#include "MooseMain.h"
#include "MooseUnitUtils.h"
#include "NonlinearSystem.h"

#include "libmesh/nonlinear_implicit_system.h"
#include "libmesh/petsc_matrix.h"

#include <vector>

TEST(KokkosMatrix, DifferentMatrix)
{
  MooseAppTestUtils::Args args(
      {"-i", "files/KokkosAutoScalingTest/scaling.i", "Executioner/automatic_scaling=false"});
  const auto app = Moose::createMooseApp("MooseUnitApp", args.argc(), args.argv());
  app->run();

  auto & problem = app->getExecutioner()->feProblem();
  auto & nl = problem.getNonlinearSystem(0);
  auto & jacobian = dynamic_cast<libMesh::PetscMatrix<Number> &>(nl.sys().get_system_matrix());

  // The initial residual is zero, so the solve can converge without assembling a Jacobian.
  problem.computeJacobian(*nl.sys().current_local_solution, jacobian, 0);

  const auto & system = problem.getKokkosFESystem(nl.number());
  auto & matrix = system.getMatrix(nl.systemMatrixTag());
  ASSERT_EQ(matrix.mat(), jacobian.mat());

  const auto clone = jacobian.zero_clone();
  auto & other = dynamic_cast<libMesh::PetscMatrix<Number> &>(*clone);
  std::vector<PetscInt> coo_i, coo_j;
  const auto create = [&](auto & target) { matrix.create(target, system, coo_i, coo_j); };
  const auto error = "Each matrix tag in a Kokkos system must use the same PETSc Mat";

  // Reusing the original Mat does not rebuild the COO indices.
  create(jacobian);
  EXPECT_TRUE(coo_i.empty());
  EXPECT_TRUE(coo_j.empty());

  EXPECT_MOOSEERROR_MSG_CONTAINS(create(other), error);

  // The same libMesh wrapper now holds a different Mat.
  jacobian.swap(other);
  EXPECT_MOOSEERROR_MSG_CONTAINS(create(jacobian), error);
  jacobian.swap(other);

  create(jacobian);
  EXPECT_EQ(matrix.mat(), jacobian.mat());
}
