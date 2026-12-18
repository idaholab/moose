//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "libmesh/nonlinear_implicit_system.h"
#include "MooseTypes.h"

namespace libMesh
{
template <typename>
class NumericVector;
class NonlinearImplicitSystem;
}

class FEProblemBase;

class ComputeResidualFunctor : public libMesh::NonlinearImplicitSystem::ComputeResidual
{
private:
  FEProblemBase & _fe_problem;

  /// Whether PETSc checks the Jacobian of every nonlinear iteration in the current solve
  bool _jacobian_checks;

  /// Whether PETSc is checking the Jacobian of the current nonlinear iteration
  bool _checking_jacobian;

public:
  ComputeResidualFunctor(FEProblemBase & fe_problem);

  void residual(const NumericVector<Number> & soln,
                NumericVector<Number> & residual,
                libMesh::NonlinearImplicitSystem & sys) override;

  /**
   * Set whether PETSc checks the Jacobian of every nonlinear iteration in the coming solve, which
   * it does between assembling that Jacobian and starting the linear solve (-snes_test_jacobian,
   * -snes_compare_explicit, ...). The residuals of such a check evaluate perturbations of the
   * current iterate, so they are not computed as nonlinear residuals and do not update state that
   * advances once per nonlinear residual, such as contact sets.
   */
  void setJacobianChecks(const bool requested);

  /// Mark that the Jacobian of the current nonlinear iteration has been assembled
  void jacobianAssembled() { _checking_jacobian = _jacobian_checks; }

  /// Mark that the linear solve of the current nonlinear iteration has started
  void linearSolveStarted() { _checking_jacobian = false; }
};
