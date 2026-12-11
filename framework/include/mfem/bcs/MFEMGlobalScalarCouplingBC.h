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

#include "MFEMIntegratedBC.h"
#include "MFEMGlobalScalarCoupling.h"

/**
 * Boundary condition coupling an MFEM field variable and an MFEM global scalar variable through the
 * linear form of an integrated boundary condition. See MFEMGlobalScalarCoupling for the terms
 * added.
 *
 * MFEMGlobalScalarCoupling is the first base class, as it must be constructed first to find the
 * field variable, whose mesh the boundary restriction of MFEMBoundaryCondition refers to.
 */
class MFEMGlobalScalarCouplingBC : public MFEMGlobalScalarCoupling, public MFEMBoundaryCondition
{
public:
  static InputParameters validParams();

  MFEMGlobalScalarCouplingBC(const InputParameters & parameters);

  /// Set the integrated boundary condition whose linear form couples the variables, acting on the
  /// field variable. Its boundary restriction is not used, as that of this object applies.
  void setLinearForm(std::shared_ptr<MFEMIntegratedBC> linear_form);

  virtual void addCouplingIntegrator(mfem::ParLinearForm & lf) override;

private:
  std::shared_ptr<MFEMIntegratedBC> _linear_form;
};

#endif
