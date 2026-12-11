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
 * Base class for contributions to the equation of an MFEM global scalar variable that involve only
 * global scalar variables. A kernel adds computeBilinearValue() times its trial variable to the
 * left hand side of the equation of its test variable, and computeLinearValue() to the right hand
 * side.
 */
class MFEMGlobalScalarKernel : public MFEMObject
{
public:
  static InputParameters validParams();

  MFEMGlobalScalarKernel(const InputParameters & parameters);

  /// Get name of the global scalar variable labelling the equation this kernel contributes to.
  const VariableName & getTestVariableName() const { return _test_var_name; }

  /// Get name of the global scalar variable that multiplies computeBilinearValue().
  /// Defaults to the name of the test variable.
  virtual const VariableName & getTrialVariableName() const { return _test_var_name; }

  /// Whether the kernel adds a term proportional to its trial variable to the left hand side.
  virtual bool isBilinear() const { return false; }

  /// Coefficient of the trial variable on the left hand side of the equation.
  virtual mfem::real_t computeBilinearValue() const { return 0.0; }

  /// Contribution to the right hand side of the equation.
  virtual mfem::real_t computeLinearValue() const { return 0.0; }

protected:
  /// Get the scalar coefficient named by parameter @p param_name, erroring unless it is one that
  /// coefficientValue() can evaluate: a number, function (other than an MFEMParsedFunction) or
  /// postprocessor.
  mfem::Coefficient & getMeshIndependentCoefficient(const std::string & param_name);

  /// Value of @p coefficient, obtained from getMeshIndependentCoefficient(), at the origin.
  static mfem::real_t coefficientValue(mfem::Coefficient & coefficient);

  /// Name of the global scalar variable labelling the equation this kernel contributes to.
  const VariableName & _test_var_name;
};

#endif
