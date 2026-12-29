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

#include "MFEMBoundaryCondition.h"

class MFEMComplexEssentialBC : public MFEMBoundaryCondition
{
public:
  static InputParameters validParams();

  MFEMComplexEssentialBC(const InputParameters & parameters);
  virtual ~MFEMComplexEssentialBC() = default;

  /// Get name of the trial variable (gridfunction) the bc acts on.
  /// Defaults to the name of the test variable labelling the weak form.
  virtual const std::string & getTrialVariableName() const { return _test_var_name; }

  /// Apply the essential BC, overwriting the values of @p gridfunc on the boundary as desired and
  /// appending the constrained true dofs to @p ess_tdofs.
  virtual void ApplyBC(mfem::ParComplexGridFunction & gridfunc, mfem::Array<int> & ess_tdofs) = 0;

protected:
  /// True dofs of @p pfes on the selected boundaries for @p component, or all components if -1.
  mfem::Array<int> getBoundaryTDofs(const mfem::ParFiniteElementSpace & pfes, int component = -1);
};

#endif
