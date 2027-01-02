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

#include "MFEMComplexEssentialBC.h"

class MFEMComplexScalarDirichletBC : public MFEMComplexEssentialBC
{
public:
  static InputParameters validParams();

  MFEMComplexScalarDirichletBC(const InputParameters & parameters);

  void ApplyBC(mfem::ParComplexGridFunction & gridfunc, mfem::Array<int> & ess_tdofs) override;

protected:
  mfem::Coefficient & _coef_real;
  mfem::Coefficient & _coef_imag;
};

#endif
