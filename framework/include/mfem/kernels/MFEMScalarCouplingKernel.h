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

#include "MFEMKernel.h"

/**
 * Base class for kernels coupling an MFEM field variable and an MFEM scalar variable. Exactly one
 * of the test and trial variables is a scalar variable; the linear form integrator returned by
 * createCouplingLFIntegrator() acts on the finite element space of the other one, the field
 * variable.
 *
 * With a scalar trial variable \f$s\f$, the kernel adds \f$s\,l(v)\f$ to the left hand side of
 * the equation of the field test variable. With a scalar test variable, it adds \f$l(u)\f$ to the
 * left hand side of the equation of the scalar variable, where \f$u\f$ is the field trial
 * variable. Here \f$l\f$ is the linear form built from createCouplingLFIntegrator(). The kernel
 * contributes no other integrators.
 */
class MFEMScalarCouplingKernel : public MFEMKernel
{
public:
  static InputParameters validParams();

  MFEMScalarCouplingKernel(const InputParameters & parameters);

  /// Create the integrator of the linear form coupling the field variable and the scalar variable.
  /// Ownership managed by the caller.
  virtual mfem::LinearFormIntegrator * createCouplingLFIntegrator() = 0;

  virtual mfem::LinearFormIntegrator * createLFIntegrator() final { return nullptr; }
  virtual mfem::BilinearFormIntegrator * createBFIntegrator() final { return nullptr; }
  virtual mfem::NonlinearFormIntegrator * createNLIntegrator() final { return nullptr; }

  virtual const VariableName & getTrialVariableName() const override { return _trial_var_name; }

  /// Whether the test variable is the scalar variable, so that the kernel contributes to the
  /// equation of the scalar variable rather than to that of the field variable.
  bool isScalarTest() const { return _scalar_test; }

protected:
  /// Name of the trial variable that the kernel is applied to.
  const VariableName _trial_var_name;
  /// Whether the test variable is the scalar variable.
  const bool _scalar_test;

private:
  /// Returns the name of whichever of the test and trial variables is not a scalar variable,
  /// erroring unless exactly one of them is.
  static const VariableName & fieldVariableName(const InputParameters & parameters);
};

#endif
