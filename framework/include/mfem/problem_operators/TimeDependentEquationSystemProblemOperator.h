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

  /// Restore the trial variables and time to the start of the step just solved, so that the step
  /// is solved again on the refined mesh rather than a further step being taken
  virtual void UpdateAfterRefinement() override;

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
  std::shared_ptr<Moose::MFEM::TimeDependentEquationSystem> _equation_system{nullptr};
  /// Time at the start of the last step taken by Solve()
  mfem::real_t _step_start_time{0};
};

} // namespace Moose::MFEM

#endif
