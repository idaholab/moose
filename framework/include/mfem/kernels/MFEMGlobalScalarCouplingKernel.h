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
 */
class MFEMGlobalScalarCouplingKernel : public MFEMKernel, public MFEMGlobalScalarCoupling
{
public:
  static InputParameters validParams();

  MFEMGlobalScalarCouplingKernel(const InputParameters & parameters);

  virtual void addCouplingIntegrator(mfem::ParLinearForm & lf) override;

  mfem::LinearFormIntegrator * createLFIntegrator() override final { return nullptr; }
  mfem::BilinearFormIntegrator * createBFIntegrator() override final { return nullptr; }
  mfem::NonlinearFormIntegrator * createNLIntegrator() override final { return nullptr; }

  virtual const VariableName & getTrialVariableName() const override;
};

#endif
