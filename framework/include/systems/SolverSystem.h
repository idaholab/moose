//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "SystemBase.h"
#include "MooseTypes.h"

#include "libmesh/system.h"

#include <string>

class SubProblem;
class FEProblemBase;

namespace SparsityPattern = libMesh::SparsityPattern;

class SolverSystem : public SystemBase
{
public:
  SolverSystem(SubProblem & subproblem,
               FEProblemBase & fe_problem,
               const std::string & name,
               Moose::VarKindType var_kind);
  virtual ~SolverSystem();

  virtual void preInit() override;
  virtual void restoreSolutions() override final;

  void serializeSolution();

  /**
   * Quit the current solve as soon as possible.
   */
  virtual void stopSolve(const ExecFlagType & exec_flag,
                         const std::set<TagID> & vector_tags_to_close) = 0;

  /**
   * Returns the convergence state
   * @return true if converged, otherwise false
   */
  virtual bool converged() = 0;

  /**
   * If the system has a kernel that corresponds to a time derivative
   */
  virtual bool containsTimeKernel() = 0;

  /**
   * Returns the names of the variables that have time derivative kernels
   * in the system.
   */
  virtual std::vector<std::string> timeKernelVariableNames() = 0;

  /**
   * Set the solution to a given vector.
   * @param soln The vector which should be treated as the solution.
   */
  void setSolution(const NumericVector<Number> & soln);

  /**
   * Apply solution under/over-relaxation against a previous solution.
   *
   * The relaxed update is:
   *   u <- relaxation_factor * u_new + (1 - relaxation_factor) * u_prev
   *
   * @param[in] relaxation_factor  The factor applied to the new solution
   * @param[in] previous_solution  The solution that the caller relaxes against, for example
   * the solution before a solve. It must have the same parallel type as the system solution vector.
   */
  void applyRelaxation(const Real relaxation_factor,
                       const NumericVector<Number> & previous_solution);

  /**
   * Set the side on which the preconditioner is applied to.
   * @param pcs The required preconditioning side
   */
  void setPCSide(MooseEnum pcs);

  /**
   * Get the current preconditioner side.
   */
  Moose::PCSideType getPCSide() const { return _pc_side; }

  /**
   * Set the norm in which the linear convergence will be measured.
   * @param kspnorm The required norm
   */
  void setMooseKSPNormType(MooseEnum kspnorm);

  /**
   * Get the norm in which the linear convergence is measured.
   */
  Moose::MooseKSPNormType getMooseKSPNormType() const { return _ksp_norm; }

  /**
   * Whether the norm type was set with setMooseKSPNormType. Otherwise the norm type is the MOOSE
   * default, which applies only where the user requests neither a norm type nor a
   * preconditioning side.
   */
  bool kspNormSetByUser() const { return _ksp_norm_set_by_user; }

  virtual const NumericVector<Number> * const & currentSolution() const override final;

  virtual void compute(ExecFlagType type) override;

protected:
  void checkInvalidSolution();

  virtual NumericVector<Number> & solutionInternal() const override final;

  /**
   * Whether a system matrix is formed from coloring. This influences things like when to compute
   * time derivatives
   */
  virtual bool matrixFromColoring() const { return false; }

  /// solution vector from solver
  const NumericVector<Number> * _current_solution;

  /// Preconditioning side
  Moose::PCSideType _pc_side;
  /// KSP norm type
  Moose::MooseKSPNormType _ksp_norm;
  /// Whether the KSP norm type was set with setMooseKSPNormType
  bool _ksp_norm_set_by_user;

  /// Boolean to see if solution is invalid
  bool _solution_is_invalid;
};

inline const NumericVector<Number> * const &
SolverSystem::currentSolution() const
{
  return _current_solution;
}

inline NumericVector<Number> &
SolverSystem::solutionInternal() const
{
  return *system().solution;
}
