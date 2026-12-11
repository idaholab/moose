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

#include "MFEMGlobalScalarKernel.h"

/**
 * \f[
 * k s
 * \f]
 * in the equation of a global scalar variable, where \f$s\f$ is a (possibly different) global
 * scalar variable and \f$k\f$ a function of time.
 */
class MFEMGlobalScalarMassKernel : public MFEMGlobalScalarKernel
{
public:
  static InputParameters validParams();

  MFEMGlobalScalarMassKernel(const InputParameters & parameters);

  virtual const VariableName & getTrialVariableName() const override { return _trial_var_name; }

  virtual bool isBilinear() const override { return true; }

  virtual mfem::real_t computeBilinearValue() const override { return functionValue(_coefficient); }

protected:
  /// Name of the global scalar variable multiplied by the coefficient.
  const VariableName _trial_var_name;
  /// Function of time providing the coefficient multiplying the trial variable.
  const Function & _coefficient;
};

#endif
