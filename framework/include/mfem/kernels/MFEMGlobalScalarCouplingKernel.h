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
 * Base class for kernels coupling an MFEM field variable and an MFEM global scalar variable through
 * an integral over the domain. See MFEMGlobalScalarCoupling for the terms added. The kernel
 * contributes no other integrators.
 *
 * MFEMGlobalScalarCoupling is the first base class, as it must be constructed first to find the
 * field variable, whose mesh the subdomain restriction of MFEMKernel refers to.
 */
class MFEMGlobalScalarCouplingKernel : public MFEMGlobalScalarCoupling, public MFEMKernel
{
public:
  static InputParameters validParams();

  MFEMGlobalScalarCouplingKernel(const InputParameters & parameters);

  virtual void addCouplingIntegrator(mfem::ParLinearForm & lf) override;

  virtual mfem::LinearFormIntegrator * createLFIntegrator() final { return nullptr; }
  virtual mfem::BilinearFormIntegrator * createBFIntegrator() final { return nullptr; }
  virtual mfem::NonlinearFormIntegrator * createNLIntegrator() final { return nullptr; }

  virtual const VariableName & getTrialVariableName() const override;
};

#endif
