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
 * Base class for real-valued MFEM variables, which in transient problems are associated with a
 * variable holding their time derivative.
 */
class MFEMVariableBase : public MFEMObject
{
public:
  static InputParameters validParams();

  MFEMVariableBase(const InputParameters & parameters);

  /// Returns the variable name corresponding to the time derivative of the variable.
  const VariableName & getTimeDerivativeName() const { return _time_derivative_name; }

private:
  /// Optional name of the time derivative to associate with this variable in transient problems.
  const VariableName _time_derivative_name;
};

#endif
