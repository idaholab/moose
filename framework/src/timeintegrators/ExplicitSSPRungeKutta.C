//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

// MOOSE includes
#include "ExplicitSSPRungeKutta.h"
#include "NonlinearSystem.h"
#include "FEProblem.h"

// libMesh includes
#include "libmesh/nonlinear_solver.h"

registerMooseObject("MooseApp", ExplicitSSPRungeKutta);

InputParameters
ExplicitSSPRungeKutta::validParams()
{
  InputParameters params = ExplicitTimeIntegrator::validParams();

  MooseEnum orders("1=1 2 3");
  params.addRequiredParam<MooseEnum>("order", orders, "Order of time integration");
  params.addClassDescription("Explicit strong stability preserving Runge-Kutta methods");
  return params;
}

ExplicitSSPRungeKutta::ExplicitSSPRungeKutta(const InputParameters & parameters)
  : ExplicitTimeIntegrator(parameters), _order(getParam<MooseEnum>("order")), _stage(0)
{
  // For SSPRK methods up to order 3, the number of stages equals the order
  _n_stages = _order;

  if (_order == 1)
  {
    _a = {{1.0}};
    _b = {1.0};
    _c = {0.0};
  }
  else if (_order == 2)
  {
    _a = {{1.0, 0.0}, {0.5, 0.5}};
    _b = {1.0, 0.5};
    _c = {0.0, 1.0};
  }
  else if (_order == 3)
  {
    _a = {{1.0, 0.0, 0.0}, {0.75, 0.25, 0.0}, {1.0 / 3.0, 0.0, 2.0 / 3.0}};
    _b = {1.0, 0.25, 2.0 / 3.0};
    _c = {0.0, 1.0, 0.5};
  }
  else
    mooseError("Invalid time integration order.");

  _solution_stage.resize(_n_stages + 1, nullptr);
  for (const auto stage : make_range(1u, _n_stages))
    _solution_intermediate_stages.push_back(
        addVector("solution_intermediate_stage_" + std::to_string(stage), false, GHOSTED));
}

void
ExplicitSSPRungeKutta::computeTimeDerivatives()
{
  // The stage solutions exist once the first solve starts
  if (_solution_stage[_stage])
  {
    if (!_sys.solutionUDot())
      mooseError("ExplicitSSPRungeKutta: Time derivative of solution (`u_dot`) is not stored. "
                 "Please set uDotRequested() to true in FEProblemBase before requesting `u_dot`.");

    NumericVector<Number> & u_dot = *_sys.solutionUDot();
    u_dot = currentSolutionUsedInTimeDerivatives();
    for (unsigned int k = 0; k <= _stage; k++)
      u_dot.add(-_a[_stage][k], *(_solution_stage[k]));
    u_dot *= 1.0 / (_b[_stage] * _dt);
    u_dot.close();
  }
  computeDuDotDu();
}

void
ExplicitSSPRungeKutta::solve()
{
  // Reset iteration counts
  _n_nonlinear_iterations = 0;
  _n_linear_iterations = 0;

  _current_time = _fe_problem.time();

  bool converged = false;

  _solution_stage[0] = &_solution_old;
  for (_stage = 0; _stage < _n_stages; _stage++)
  {
    if (_stage > 0)
    {
      auto & stage_solution = *_solution_intermediate_stages[_stage - 1];
      stage_solution = *_solution;
      _solution_stage[_stage] = &stage_solution;
    }

    converged = solveStage();
    if (!converged)
      return;
  }

  if (_stage == _n_stages)
    // We made it to the end of the solve. We may call functions like computeTimeDerivatives later
    // for postprocessing purposes in which case we need to ensure we're accessing our data
    // correctly (e.g. not out-of-bounds)
    --_stage;
}

bool
ExplicitSSPRungeKutta::solveStage()
{
  // The last stage computes the solution at the end of the step. An earlier stage computes the
  // solution at the time of the next stage.
  const Real time_old = _fe_problem.timeOld();
  const Real dt = _current_time - time_old;
  const Real new_time = _stage + 1 < _n_stages ? time_old + _c[_stage + 1] * dt : _current_time;
  const Real stage_time = time_old + _c[_stage] * dt;
  _fe_problem.time() = new_time;
  _nl->setInitialSolution();

  // Compute the mass matrix at the previous stage solution, as the residual
  auto & mass_matrix = _nonlinear_implicit_system->get_system_matrix();
  _fe_problem.time() = stage_time;
  _fe_problem.computeJacobianTag(*_solution_stage[_stage], mass_matrix, _Ke_time_tag);

  // Compute the residual, evaluating the explicit terms at the previous stage solution, and move
  // it to the RHS
  computeExplicitResidual(*_solution_stage[_stage], stage_time, new_time);
  *_explicit_residual *= -1.0;

  // Perform the linear solve
  bool converged = performExplicitSolve(mass_matrix);

  // Update the solution: u^(s) = u^(s-1) + du^(s)
  *_nonlinear_implicit_system->solution += *_solution_update;

  // Enforce contraints on the solution
  DofMap & dof_map = _nonlinear_implicit_system->get_dof_map();
  dof_map.enforce_constraints_exactly(*_nonlinear_implicit_system,
                                      _nonlinear_implicit_system->solution.get());
  _nonlinear_implicit_system->update();

  _nl->setSolution(*_nonlinear_implicit_system->current_local_solution);

  _nonlinear_implicit_system->nonlinear_solver->converged = converged;

  return converged;
}

void
ExplicitSSPRungeKutta::postResidual(NumericVector<Number> & residual)
{
  residual += *_Re_time;
  residual += *_Re_non_time;
  residual.close();
}

Real
ExplicitSSPRungeKutta::duDotDuCoeff() const
{
  return Real(1) / _b[_stage];
}
