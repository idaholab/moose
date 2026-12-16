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

#include "MFEMVariableBase.h"

/**
 * Constructs and stores an mfem::ParGridFunction object.
 */
class MFEMVariable : public MFEMVariableBase
{
public:
  static InputParameters validParams();

  MFEMVariable(const InputParameters & parameters);

  /// Returns a shared pointer to the constructed gridfunction.
  std::shared_ptr<mfem::ParGridFunction> getGridFunction() const { return _gridfunction; }

  /// Declare default coefficients associated with this gridfunction
  void declareCoefficients();

protected:
  /// The underlying MFEM FESpace - always populated regardless of which parameter was used.
  std::shared_ptr<mfem::ParFiniteElementSpace> _par_fespace;
  bool _is_scalar = false;

private:
  /// Constructs the gridfunction.
  const std::shared_ptr<mfem::ParGridFunction> buildGridFunction();

  /// Stores the constructed gridfunction.
  std::shared_ptr<mfem::ParGridFunction> _gridfunction = nullptr;
};

#endif
