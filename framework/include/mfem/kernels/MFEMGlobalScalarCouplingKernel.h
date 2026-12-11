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
#include "MFEMGlobalScalarCoupling.h"

/**
 * Kernel coupling an MFEM field variable and an MFEM global scalar variable through the linear form
 * of another kernel, integrated over the domain. See MFEMGlobalScalarCoupling for the terms added.
 * The kernel contributes no other integrators.
 *
 * MFEMGlobalScalarCoupling is the first base class, as it must be constructed first to find the
 * field variable, whose mesh the subdomain restriction of MFEMKernel refers to.
 */
class MFEMGlobalScalarCouplingKernel : public MFEMGlobalScalarCoupling, public MFEMKernel
{
public:
  static InputParameters validParams();

  MFEMGlobalScalarCouplingKernel(const InputParameters & parameters);

  /// Set the kernel whose linear form couples the variables, acting on the field variable. Its
  /// subdomain restriction is not used, as that of this object applies.
  void setLinearForm(std::shared_ptr<MFEMKernel> linear_form);

  virtual void addCouplingIntegrator(mfem::ParLinearForm & lf) override;

  virtual mfem::LinearFormIntegrator * createLFIntegrator() final { return nullptr; }
  virtual mfem::BilinearFormIntegrator * createBFIntegrator() final { return nullptr; }
  virtual mfem::NonlinearFormIntegrator * createNLIntegrator() final { return nullptr; }

  virtual const VariableName & getTrialVariableName() const override;

private:
  std::shared_ptr<MFEMKernel> _linear_form;
};

#endif
