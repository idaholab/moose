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
 * s\,(f, \vec v \cdot \hat n)_{\partial\Omega} \quad \text{or} \quad (f, \vec u \cdot \hat
 * n)_{\partial\Omega}
 * \f]
 * coupling an H(div) conforming field variable and a global scalar variable through its normal
 * component on a boundary.
 */
class MFEMVectorFEBoundaryFluxGlobalScalarCouplingBC : public MFEMGlobalScalarCouplingBC
{
public:
  static InputParameters validParams();

  MFEMVectorFEBoundaryFluxGlobalScalarCouplingBC(const InputParameters & parameters);

  virtual mfem::LinearFormIntegrator * createCouplingLFIntegrator() override;

protected:
  mfem::Coefficient & _coef;
};

#endif
