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

#include "MFEMBoundaryCondition.h"

/**
 * Base class for boundary conditions coupling an MFEM field variable and an MFEM global scalar
 * variable through an integral over the boundary. Exactly one of the test and trial variables is a
 * global scalar variable; the boundary linear form integrator returned by
 * createCouplingLFIntegrator() acts on the finite element space of the other one, the field
 * variable.
 *
 * With a global scalar trial variable \f$s\f$, the boundary condition adds \f$s\,l(v)\f$ to the
 * left hand side of the equation of the field test variable. With a global scalar test variable, it
 * adds \f$l(u)\f$ to the left hand side of the equation of the global scalar variable, where
 * \f$u\f$ is the field trial variable. Here \f$l\f$ is the boundary linear form built from
 * createCouplingLFIntegrator().
 */
class MFEMGlobalScalarCouplingBC : public MFEMBoundaryCondition
{
public:
  static InputParameters validParams();

  MFEMGlobalScalarCouplingBC(const InputParameters & parameters);

  /// Create the integrator of the boundary linear form coupling the field variable and the global
  /// scalar variable. Ownership managed by the caller.
  virtual mfem::LinearFormIntegrator * createCouplingLFIntegrator() = 0;

  /// Get name of the trial variable the boundary condition acts on.
  const VariableName & getTrialVariableName() const { return _trial_var_name; }

  /// Whether the test variable is the global scalar variable, so that the boundary condition
  /// contributes to the equation of the global scalar variable rather than to that of the field
  /// variable.
  bool isGlobalScalarTest() const { return _global_scalar_test; }

protected:
  /// Name of the trial variable that the boundary condition is applied to.
  const VariableName _trial_var_name;
  /// Whether the test variable is the global scalar variable.
  const bool _global_scalar_test;
};

#endif
