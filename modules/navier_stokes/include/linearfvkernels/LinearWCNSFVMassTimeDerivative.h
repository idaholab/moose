//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "LinearFVElementalKernel.h"

/**
 * Mass storage term eps * d(rho)/dt of the weakly-compressible continuity equation, added to the
 * pressure correction equation of the segregated linear FV solvers.
 */
class LinearWCNSFVMassTimeDerivative : public LinearFVElementalKernel
{
public:
  static InputParameters validParams();

  LinearWCNSFVMassTimeDerivative(const InputParameters & params);

  virtual Real computeMatrixContribution() override;
  virtual Real computeRightHandSideContribution() override;

protected:
  /// The stored density, whose time derivative is the discrete d(rho)/dt of the storage terms
  const Moose::Functor<Real> & _rho;
  /// The porosity
  const Moose::Functor<Real> & _eps;
};
