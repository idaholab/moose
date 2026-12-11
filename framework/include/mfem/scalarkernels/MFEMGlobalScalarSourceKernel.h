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

#include "MFEMGlobalScalarKernel.h"

/**
 * \f[
 * f
 * \f]
 * on the right hand side of the equation of a global scalar variable, where \f$f\f$ is a scalar
 * coefficient evaluated at the origin.
 */
class MFEMGlobalScalarSourceKernel : public MFEMGlobalScalarKernel
{
public:
  static InputParameters validParams();

  MFEMGlobalScalarSourceKernel(const InputParameters & parameters);

  virtual mfem::real_t computeLinearValue() const override { return coefficientValue(_coef); }

protected:
  /// Scalar coefficient providing the source.
  mfem::Coefficient & _coef;
};

#endif
