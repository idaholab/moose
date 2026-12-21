//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

// MOOSE includes
#include "ActuallyExplicitEuler.h"
#include "NonlinearSystem.h"
#include "FEProblem.h"

// libMesh includes
#include "libmesh/nonlinear_solver.h"

registerMooseObject("MooseApp", ActuallyExplicitEuler);

InputParameters
ActuallyExplicitEuler::validParams()
{
  InputParameters params = ExplicitTimeIntegrator::validParams();

  params.addClassDescription(
      "Implementation of Explicit/Forward Euler without invoking any of the nonlinear solver");

  params.addParam<bool>("use_constant_mass",
                        false,
                        "If set to true, will only compute the mass matrix in the first time step, "
                        "and keep using it throughout the simulation.");

  return params;
}

ActuallyExplicitEuler::ActuallyExplicitEuler(const InputParameters & parameters)
  : ExplicitTimeIntegrator(parameters), _constant_mass(getParam<bool>("use_constant_mass"))
{
}

void
ActuallyExplicitEuler::computeTimeDerivatives()
{
  if (!_sys.solutionUDot())
    mooseError("ActuallyExplicitEuler: Time derivative of solution (`u_dot`) is not stored. Please "
               "set uDotRequested() to true in FEProblemBase before requesting `u_dot`.");

  NumericVector<Number> & u_dot = *_sys.solutionUDot();
  u_dot = currentSolutionUsedInTimeDerivatives();
  computeTimeDerivativeHelper(u_dot, _solution_old);
  u_dot.close();
  computeDuDotDu();
}

void
ActuallyExplicitEuler::solve()
{
  // Reset iteration counts
  _n_nonlinear_iterations = 0;
  _n_linear_iterations = 0;

  // NonlinearSystemBase::setInitialSolution() has made the solution the initial guess
  _current_time = _fe_problem.time();

  // Compute the mass matrix at the old solution and the old time, as the residual. The cached
  // matrix is not checkpointed, so on the first time step after a recover it must be rebuilt once
  // even though _t_step itself resumes past 1 in that case. Guard on
  // _recomputed_mass_matrix_after_recover so later time steps still reuse it.
  auto & mass_matrix = _nonlinear_implicit_system->get_system_matrix();
  const bool recompute_after_recover =
      _app.isRecovering() && !_recomputed_mass_matrix_after_recover;
  if (!_constant_mass || (_constant_mass && (_t_step == 1 || recompute_after_recover)))
  {
    _fe_problem.time() = _fe_problem.timeOld();
    _fe_problem.computeJacobianTag(_solution_old, mass_matrix, _Ke_time_tag);
    _recomputed_mass_matrix_after_recover = true;
  }

  // Compute the residual, evaluating the explicit terms at the old solution, and move it to the RHS
  computeExplicitResidual(_solution_old, _fe_problem.timeOld(), _current_time);
  *_explicit_residual *= -1.0;

  // Perform the linear solve
  bool converged = performExplicitSolve(mass_matrix);

  // Update the solution
  *_nonlinear_implicit_system->solution += *_solution_update;

  // Constraints may be solved in an uncoupled way. For example, momentum-balance equations may be
  // solved node-wise and then the solution (e.g. velocities or positions)can be applied to those
  // nodes without solving for such constraints on a system level. This strategy is being used for
  // node-face contact in explicit dynamics.
  _nl->overwriteNodeFace(*_nonlinear_implicit_system->solution);

  // Enforce contraints on the solution
  DofMap & dof_map = _nonlinear_implicit_system->get_dof_map();
  dof_map.enforce_constraints_exactly(*_nonlinear_implicit_system,
                                      _nonlinear_implicit_system->solution.get());
  _nonlinear_implicit_system->update();

  _nl->setSolution(*_nonlinear_implicit_system->current_local_solution);

  _nonlinear_implicit_system->nonlinear_solver->converged = converged;
}

void
ActuallyExplicitEuler::postResidual(NumericVector<Number> & residual)
{
  residual += *_Re_time;
  residual += *_Re_non_time;
  residual.close();
}
