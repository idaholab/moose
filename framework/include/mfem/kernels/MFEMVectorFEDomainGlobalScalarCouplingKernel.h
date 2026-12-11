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

#include "MFEMGlobalScalarCouplingKernel.h"

/**
 * \f[
 * s\,(\vec f, \vec v) \quad \text{or} \quad (\vec f, \vec u)
 * \f]
 * coupling an H(curl) or H(div) conforming field variable and a global scalar variable.
 */
class MFEMVectorFEDomainGlobalScalarCouplingKernel : public MFEMGlobalScalarCouplingKernel
{
public:
  static InputParameters validParams();

  MFEMVectorFEDomainGlobalScalarCouplingKernel(const InputParameters & parameters);

protected:
  virtual mfem::LinearFormIntegrator * createCouplingLFIntegrator() override;

  mfem::VectorCoefficient & _vec_coef;
};

#endif
