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

#include "FixedPointSolve.h"

// System includes
#include <string>

/**
 * MultiApp fixed point iteration for MFEM problems. Only plain Picard iteration is supported, so
 * the hooks that store and transform variables and postprocessors are no-ops, and the constructor
 * rejects the settings that would need them.
 */
class MFEMFixedPointSolve : public FixedPointSolve
{
public:
  MFEMFixedPointSolve(Executioner & ex);

  virtual ~MFEMFixedPointSolve() = default;

  /// Nothing is transformed, so no storage is allocated
  virtual void allocateStorage(const bool /*primary*/) override {};

  /// The convergence history of the coupling is not printed for MFEM problems
  virtual void printFixedPointConvergenceHistory(
      Real /*initial_norm*/,
      const std::vector<Real> & /*timestep_begin_norms*/,
      const std::vector<Real> & /*timestep_end_norms*/) const override {};

  /// MFEM problems keep no previous fixed point solutions of libMesh systems, so error if called
  virtual void copyPreviousFixedPointSolutionForSystem(SystemBase * sys) override;

protected:
  /// No variables are transformed, so there are no degrees of freedom to find
  virtual void
  updateVariableDoFsForTransform(const std::vector<std::string> & /*transformed_var_names*/,
                                 const bool /*primary*/) override {};

  /// No variables are transformed, so their values are not saved
  virtual void saveVariableValues(const bool /*primary*/) override {};

  /// No postprocessors are transformed, so their values are not saved
  virtual void savePostprocessorValues(const bool /*primary*/) override {};

  /// Nothing is transformed, so no values are saved
  virtual void saveAllValues(const bool /*primary*/) override {};

  /// Every update is a plain Picard update
  virtual bool useFixedPointAlgorithmUpdateInsteadOfPicard(const bool /*primary*/) override
  {
    return false;
  }

  /// No previous fixed point solutions are kept, so none are copied
  virtual void copyPreviousFixedPointSolutions() override {};

  /// No postprocessors are transformed
  virtual void transformPostprocessors(const bool /*primary*/) override {};

  /// No variables are transformed
  virtual void transformVariables(const bool /*primary*/) override {};
};

#endif
