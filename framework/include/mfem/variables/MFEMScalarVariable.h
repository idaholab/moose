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

#include "MFEMObject.h"

/**
 * Constructs and stores the value of a scalar variable: a single global unknown, not associated
 * with any finite element space, that is solved for together with the MFEM field variables.
 *
 * The value is replicated on every rank. In the true-DoF vectors of an MFEM solve, the scalar
 * variable occupies one block whose single entry is owned by rank 0.
 */
class MFEMScalarVariable : public MFEMObject
{
public:
  static InputParameters validParams();

  MFEMScalarVariable(const InputParameters & parameters);

  /// Returns a shared pointer to the replicated value of the scalar variable.
  std::shared_ptr<mfem::Vector> getValue() const { return _value; }

  /// Returns the variable name corresponding to the time derivative of the scalar variable.
  const VariableName & getTimeDerivativeName() const { return _time_derivative_name; }

private:
  /// Replicated value of the scalar variable.
  const std::shared_ptr<mfem::Vector> _value;

  /// Optional name of the time derivative to associate with this variable in transient problems.
  const VariableName _time_derivative_name;
};

#endif
