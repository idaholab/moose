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

#include "MooseObjectAction.h"

/**
 * Adds the kernel or integrated boundary condition whose linear form couples the variables of an
 * MFEMGlobalScalarCouplingKernel or MFEMGlobalScalarCouplingBC.
 */
class AddMFEMGlobalScalarCouplingLinearFormAction : public MooseObjectAction
{
public:
  static InputParameters validParams();

  AddMFEMGlobalScalarCouplingLinearFormAction(const InputParameters & parameters);

  virtual void act() override;
};

#endif
