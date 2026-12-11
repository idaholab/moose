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

#include "InputParameters.h"
#include "MooseTypes.h"
#include "libmesh/ignore_warnings.h"
#include "mfem.hpp"
#include "libmesh/restore_warnings.h"

#include <memory>

/**
 * Interface for objects coupling an MFEM field variable and an MFEM global scalar variable through
 * a linear form \f$l\f$ on the finite element space of the field variable, which is that of a
 * kernel or integrated boundary condition held by the object. Exactly one of the test and trial
 * variables is a global scalar variable.
 *
 * With a global scalar trial variable \f$s\f$, the object adds \f$s\,l(v)\f$ to the left hand side
 * of the equation of the field test variable. With a global scalar test variable, it adds
 * \f$l(u)\f$ to the left hand side of the equation of the global scalar variable, where \f$u\f$ is
 * the field trial variable.
 */
class MFEMGlobalScalarCoupling
{
public:
  static InputParameters validParams();

  MFEMGlobalScalarCoupling(const InputParameters & parameters);
  virtual ~MFEMGlobalScalarCoupling() = default;

  /// Add the integrator of the linear form coupling the field variable and the global scalar
  /// variable to @p lf, over the part of the mesh the object is restricted to.
  virtual void addCouplingIntegrator(mfem::ParLinearForm & lf) = 0;

  /// Whether the test variable is the global scalar variable, so that the object contributes to the
  /// equation of the global scalar variable rather than to that of the field variable.
  bool isGlobalScalarTest() const { return _global_scalar_test; }

  /// Get name of the field variable, or of its time derivative if that is the trial variable.
  const VariableName & getFieldVariableName() const { return _field_var_name; }

  /// Get name of the global scalar variable, or of its time derivative if that is the trial
  /// variable.
  const VariableName & getGlobalScalarVariableName() const { return _global_scalar_var_name; }

protected:
  /// Error unless @p object, a kernel or integrated boundary condition, contributes a linear form
  /// and no bilinear or nonlinear form, which the coupling would otherwise silently omit.
  template <typename T>
  static void checkLinearForm(T & object);

private:
  /// Whether the test variable is the global scalar variable.
  const bool _global_scalar_test;
  /// Name of whichever of the test and trial variables is the field variable.
  const VariableName _field_var_name;
  /// Name of whichever of the test and trial variables is the global scalar variable.
  const VariableName _global_scalar_var_name;
};

template <typename T>
void
MFEMGlobalScalarCoupling::checkLinearForm(T & object)
{
  const std::unique_ptr<mfem::LinearFormIntegrator> lf_integ(object.createLFIntegrator());
  const std::unique_ptr<mfem::BilinearFormIntegrator> blf_integ(object.createBFIntegrator());
  const std::unique_ptr<mfem::NonlinearFormIntegrator> nlf_integ(object.createNLIntegrator());
  if (!lf_integ || blf_integ || nlf_integ)
    object.mooseError(
        "An MFEM field variable and an MFEM global scalar variable can only be coupled through an "
        "object that contributes a linear form, and no bilinear or nonlinear form.");
}

#endif
