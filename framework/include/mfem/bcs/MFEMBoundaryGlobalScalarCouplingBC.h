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

#include "MFEMGlobalScalarCouplingBC.h"

/**
 * \f[
 * s\,(f, v)_{\partial\Omega} \quad \text{or} \quad (f, u)_{\partial\Omega}
 * \f]
 * coupling a scalar-valued field variable and a global scalar variable on a boundary.
 */
class MFEMBoundaryGlobalScalarCouplingBC : public MFEMGlobalScalarCouplingBC
{
public:
  static InputParameters validParams();

  MFEMBoundaryGlobalScalarCouplingBC(const InputParameters & parameters);

  virtual mfem::LinearFormIntegrator * createCouplingLFIntegrator() override;

protected:
  mfem::Coefficient & _coef;
};

#endif
