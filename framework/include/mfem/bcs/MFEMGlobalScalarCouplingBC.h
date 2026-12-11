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
#include "MFEMGlobalScalarCoupling.h"

/**
 * Base class for boundary conditions coupling an MFEM field variable and an MFEM global scalar
 * variable through an integral over the boundary. See MFEMGlobalScalarCoupling for the terms added.
 *
 * MFEMGlobalScalarCoupling is the first base class, as it must be constructed first to find the
 * field variable, whose mesh the boundary restriction of MFEMBoundaryCondition refers to.
 */
class MFEMGlobalScalarCouplingBC : public MFEMGlobalScalarCoupling, public MFEMBoundaryCondition
{
public:
  static InputParameters validParams();

  MFEMGlobalScalarCouplingBC(const InputParameters & parameters);

  virtual void addCouplingIntegrator(mfem::ParLinearForm & lf) override;
};

#endif
