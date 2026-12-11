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
 * s\,(\hat n \times \vec f, \vec v)_{\partial\Omega} \quad \text{or} \quad (\hat n \times \vec f,
 * \vec u)_{\partial\Omega}
 * \f]
 * coupling an H(curl) conforming field variable in 3D and a global scalar variable through its
 * tangential component on a boundary.
 */
class MFEMVectorFEBoundaryTangentGlobalScalarCouplingBC : public MFEMGlobalScalarCouplingBC
{
public:
  static InputParameters validParams();

  MFEMVectorFEBoundaryTangentGlobalScalarCouplingBC(const InputParameters & parameters);

protected:
  virtual mfem::LinearFormIntegrator * createCouplingLFIntegrator() override;

  mfem::VectorCoefficient & _vec_coef;
};

#endif
