//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#pragma once

#include "TimeDependentProblemOperator.h"
#include "EquationSystemInterface.h"
#include "TimeDependentEquationSystem.h"

namespace Moose::MFEM
{

/// Problem operator for time-dependent problems with an equation system.
class TimeDependentEquationSystemProblemOperator : public TimeDependentProblemOperator,
                                                   public EquationSystemInterface
{
public:
  TimeDependentEquationSystemProblemOperator(MFEMProblem & problem,
                                             const std::string & weak_form_name = "");

  virtual void SetGridFunctions() override;
  virtual void Init() override;
  virtual void ImplicitSolve(const mfem::real_t, const mfem::Vector &, mfem::Vector &) override;
  virtual void Solve() override;
  virtual void advanceState() override;
  virtual mfem::real_t computeResidualL2Norm() override;

  [[nodiscard]] virtual Moose::MFEM::TimeDependentEquationSystem *
  GetEquationSystem() const override
  {
    mooseAssert(_equation_system,
                "No TimeDependentEquationSystem in TimeDependentEquationSystemProblemOperator.");
    return _equation_system.get();
  }

protected:
  /// Form equation-system state for the current implicit time step.
  void FormEquationSystemOperator(mfem::real_t dt);

private:
  /// Copy the true DoFs of the trial variables into true_dofs. Reads the grid functions rather
  /// than the true vector aliasing them, which is stale after anything that writes the grid
  /// functions directly, such as restoring a MultiApp backup.
  void GetTrialTrueDofs(mfem::BlockVector & true_dofs) const;

  std::shared_ptr<Moose::MFEM::TimeDependentEquationSystem> _equation_system{nullptr};

  /// True DoFs of the trial variables at the start of the current time step. Every solve of the
  /// step starts from them, so that solving the step again, as in fixed point iterations or after a
  /// rejected step, does not advance the solution further.
  mfem::BlockVector _old_true_solution;
};

} // namespace Moose::MFEM

#endif
