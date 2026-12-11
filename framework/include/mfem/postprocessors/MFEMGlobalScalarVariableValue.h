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

#include "MFEMPostprocessor.h"

/**
 * Reports the value of an MFEM global scalar variable.
 */
class MFEMGlobalScalarVariableValue : public MFEMPostprocessor
{
public:
  static InputParameters validParams();

  MFEMGlobalScalarVariableValue(const InputParameters & parameters);

  void initialize() override {}
  void execute() override {}

  PostprocessorValue getValue() const override final { return _value(0); }

private:
  /// Return the replicated value of the variable named by parameter 'variable', erroring if it is
  /// not a global scalar variable
  const mfem::Vector & getVariableValue();

  /// Replicated value of the global scalar variable
  const mfem::Vector & _value;
};

#endif
