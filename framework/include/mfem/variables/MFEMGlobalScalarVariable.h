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
 * Constructs and stores the value of a global scalar variable: a single unknown, not associated
 * with any finite element space, that is solved for together with the MFEM field variables.
 *
 * The value is replicated on every rank. In the true-DoF vectors of an MFEM solve, the global
 * scalar variable occupies one block whose single entry is owned by rank 0.
 */
class MFEMGlobalScalarVariable : public MFEMVariableBase
{
public:
  static InputParameters validParams();

  MFEMGlobalScalarVariable(const InputParameters & parameters);

  /// Returns a shared pointer to the replicated value of the global scalar variable.
  std::shared_ptr<mfem::Vector> getValue() const { return _value; }

private:
  /// Replicated value of the global scalar variable.
  const std::shared_ptr<mfem::Vector> _value;
};

#endif
