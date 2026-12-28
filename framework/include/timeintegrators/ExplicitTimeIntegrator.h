//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "TimeIntegrator.h"
#include "MeshChangedInterface.h"

#include "libmesh/linear_solver.h"
#include "libmesh/preconditioner.h"
#include "libmesh/numeric_vector.h"

#include "LumpedPreconditioner.h"

/**
 * Base class for explicit time integrators that are implemented without using
 * a nonlinear solver.
 */
class ExplicitTimeIntegrator : public TimeIntegrator, public MeshChangedInterface
{
public:
  static InputParameters validParams();

  ExplicitTimeIntegrator(const InputParameters & parameters);

  virtual void initialSetup() override;
  virtual void init() override;
  virtual void preSolve() override;
  virtual void meshChanged() override;
  virtual bool isExplicit() const override { return true; }

protected:
  void setupSolver();

  enum SolveType
  {
    CONSISTENT,
    LUMPED,
    LUMP_PRECONDITIONED
  };

  /**
   * Solves a linear system using the chosen solve type
   *
   * @param[in] mass_matrix   Mass matrix
   */
  virtual bool performExplicitSolve(SparseMatrix<Number> & mass_matrix);

  /**
   * Solves a linear system
   *
   * @param[in] mass_matrix   Mass matrix
   */
  bool solveLinearSystem(SparseMatrix<Number> & mass_matrix);

  /**
   * Check for the linear solver convergence
   */
  bool checkLinearConvergence();

  /**
   * Compute the residual of a stage into _explicit_residual, as a Newton solve would at the
   * initial guess, except that the explicit terms use the old solution:
   * - The time and non-time residuals use the old solution at the old time. The time derivatives
   *   differentiate the current solution, see currentSolutionUsedInTimeDerivatives().
   * - The nodal boundary conditions use the initial guess at the new time. They replace their
   *   rows of the sum.
   * @param old_solution The solution at which the method evaluates its explicit terms
   * @param old_time The time of old_solution
   * @param new_time The time of the solution that the stage computes
   */
  void
  computeExplicitResidual(const NumericVector<Number> & old_solution, Real old_time, Real new_time);

  /**
   * @returns The current solution of the libMesh system, which the time derivatives
   * differentiate. This is what leads to the implicit system with the mass matrix operator. It
   * holds the initial guess for the single Newton iteratue peformed within the explicit integrator.
   * The guess is computed from \p NonlinearSystemBase::setInitialSolution() so it includes the
   * effect of predictors and nodal boundary conditions evaluated at the \emph current time.
   */
  const NumericVector<Number> & currentSolutionUsedInTimeDerivatives() const;

  /**
   * @returns the mass matrix tag ID
   */
  virtual TagID massMatrixTagID() const { return _Ke_time_tag; }

  /// Solve type for how mass matrix is handled
  MooseEnum _solve_type;

  /// Residual used for the RHS
  NumericVector<Real> * _explicit_residual;

  /// Solution vector for the linear solve
  NumericVector<Real> * _solution_update;

  /// Diagonal of the lumped mass matrix (and its inversion)
  NumericVector<Real> * _mass_matrix_diag_inverted;

  /// Vector of 1's to help with creating the lumped mass matrix
  NumericVector<Real> * _ones;

  /// For computing the mass matrix
  TagID _Ke_time_tag;

  /// For solving with lumped preconditioning. Declared before _linear_solver so that it is
  /// destroyed after the solver, which keeps a pointer to it and touches it on destruction.
  std::unique_ptr<LumpedPreconditioner> _preconditioner;

  /// For solving with the consistent matrix
  std::unique_ptr<libMesh::LinearSolver<Number>> _linear_solver;

  /// Save off current time to reset it back and forth
  Real _current_time;
};
