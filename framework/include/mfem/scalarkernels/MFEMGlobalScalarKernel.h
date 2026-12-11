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
 * global scalar variables. A kernel adds the value of getBilinearCoefficient() times its trial
 * variable to the left hand side of the equation of its test variable, and the value of
 * getLinearCoefficient() to the right hand side. Either may be null, adding no such term, and
 * derived classes should obtain them from getMeshIndependentCoefficient().
 */
class MFEMGlobalScalarKernel : public MFEMObject
{
public:
  static InputParameters validParams();

  MFEMGlobalScalarKernel(const InputParameters & parameters);

  /// Get name of the global scalar variable labelling the equation this kernel contributes to.
  const VariableName & getTestVariableName() const { return _test_var_name; }

  /// Get name of the global scalar variable that multiplies getBilinearCoefficient().
  /// Defaults to the name of the test variable.
  virtual const VariableName & getTrialVariableName() const { return _test_var_name; }

  /// Get the coefficient of the trial variable on the left hand side of the equation, or null if
  /// the kernel adds no term proportional to its trial variable.
  virtual mfem::Coefficient * getBilinearCoefficient() const { return nullptr; }

  /// Get the coefficient added to the right hand side of the equation, or null if there is none.
  virtual mfem::Coefficient * getLinearCoefficient() const { return nullptr; }

  /// Value of @p coefficient, obtained from getMeshIndependentCoefficient(), at the origin.
  static mfem::real_t coefficientValue(mfem::Coefficient & coefficient);

protected:
  /// Get the scalar coefficient named by parameter @p param_name, erroring unless it is one that
  /// coefficientValue() can evaluate: a number, function (other than an MFEMParsedFunction) or
  /// postprocessor, or a material property defined by one of these without block restriction.
  mfem::Coefficient & getMeshIndependentCoefficient(const std::string & param_name);

  /// Name of the global scalar variable labelling the equation this kernel contributes to.
  const VariableName & _test_var_name;
};

#endif
