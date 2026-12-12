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

#include "MFEMGlobalScalarMassKernel.h"

/**
 * \f[
 * k \dot{s}
 * \f]
 * on the left hand side of the equation of a global scalar variable, where \f$s\f$ is a (possibly
 * different) global scalar variable and \f$k\f$ a scalar coefficient evaluated at the origin.
 */
class MFEMGlobalScalarTimeDerivativeMassKernel : public MFEMGlobalScalarMassKernel
{
public:
  static InputParameters validParams();

  MFEMGlobalScalarTimeDerivativeMassKernel(const InputParameters & parameters);

  virtual const VariableName & getTrialVariableName() const override { return _var_dot_name; }

protected:
  /// Name of the global scalar variable representing the time derivative of the trial variable.
  const VariableName _var_dot_name;
};

#endif
