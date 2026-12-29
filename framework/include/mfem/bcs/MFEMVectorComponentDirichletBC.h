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

#include "MFEMEssentialBC.h"

class MFEMVectorComponentDirichletBC : public MFEMEssentialBC
{
public:
  static InputParameters validParams();

  MFEMVectorComponentDirichletBC(const InputParameters & parameters);
  ~MFEMVectorComponentDirichletBC() override = default;

  void ApplyBC(mfem::GridFunction & gridfunc) override;
  int getComponent() const override { return static_cast<int>(_component); }

protected:
  mfem::Coefficient & _coef;
  const unsigned int _component;
};

#endif
