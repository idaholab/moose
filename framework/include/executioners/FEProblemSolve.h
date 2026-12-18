//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "MultiSystemSolveObject.h"

class Convergence;
class Executor;

/**
 * Solves a finite element problem with executors: one SystemSolveExecutor per solver system and one
 * MultiSystemFixedPointExecutor that sweeps over them. The executors are owned by the application.
 */
class FEProblemSolve : public MultiSystemSolveObject
{
public:
  FEProblemSolve(Executioner & ex);

  static InputParameters feProblemDefaultConvergenceParams();
  static InputParameters validParams();

  /// The line searches of the contact module
  static const std::set<std::string> & contactLineSearches();

  /**
   * Adds the contact line searches to the line_search parameter of \p params, and adds the
   * parameters of the contact line search. \p params must already have the line_search parameter
   * of Moose::PetscSupport::lineSearchParams.
   */
  static void addContactLineSearchParams(InputParameters & params);

  virtual void initialSetup() override;

  /**
   * Picard solve the FEProblem.
   * @return True if solver is converged.
   */
  virtual bool solve() override;

  virtual void setInnerSolve(SolveObject &) override
  {
    mooseError("Cannot set inner solve for FEProblemSolve");
  }

  /**
   * Return the number of grid sequencing steps
   */
  unsigned int numGridSteps() const { return _num_grid_steps; }

protected:
  /// Helper routine to get the nonlinear system parameter at the right index.
  /// If a single value is passed for the parameter, then that value is used
  /// @tparam T the parameter is of type std::vector<T>
  /// @param param_name name of the parameter
  /// @param index index of the nonlinear system
  /// @return parameter for that nonlinear system
  template <typename T>
  T getParamFromNonlinearSystemVectorParam(const std::string & param_name,
                                           unsigned int index) const;

  /// The line searches of the contact module
  static std::set<std::string> const _contact_line_searches;

  /// The number of steps to perform in a grid sequencing algorithm. This is one
  /// less than the number of grids requested by the user in their input,
  /// e.g. if they requested num_grids = 1, then there won't be any steps
  /// because we only need to perform one solve per time-step. Storing this
  /// member in this way allows for easy boolean operations, e.g. if (_num_grid_steps)
  /// as opposed to if (_num_grids)
  const unsigned int _num_grid_steps;

  /// Performs setup related to Convergence objects
  void convergenceSetup();

  /// Builds the executors that solve the systems, see the class description
  void addExecutors();

  /// The executor that runs the multi-system fixed point iteration over the system solves
  Executor * _fixed_point_executor = nullptr;
};
