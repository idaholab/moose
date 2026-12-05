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

#include "MFEMScalarMassKernel.h"

/**
 * \f[
 * k \dot{s}
 * \f]
 * in the equation of a scalar variable, where \f$s\f$ is a (possibly different) scalar variable and
 * \f$k\f$ a function of time.
 */
class MFEMScalarTimeDerivativeMassKernel : public MFEMScalarMassKernel
{
public:
  static InputParameters validParams();

  MFEMScalarTimeDerivativeMassKernel(const InputParameters & parameters);

  virtual const VariableName & getTrialVariableName() const override { return _var_dot_name; }

protected:
  /// Name of the scalar variable representing the time derivative of the trial variable.
  const VariableName _var_dot_name;
};

#endif
