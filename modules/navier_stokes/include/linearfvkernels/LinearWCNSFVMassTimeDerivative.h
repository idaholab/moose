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

class TimeIntegrator;

/**
 * Mass storage term eps * d(rho)/dt of the weakly-compressible continuity equation, added to the
 * pressure correction equation of the segregated linear FV solvers. The density dependence on
 * the pressure is linearized about the current iterate, rho ~= rho^k + psi (p - p^k), with
 * psi = d(rho)/dp, which adds a positive diagonal and keeps rho(p) stable at small time steps.
 */
class LinearWCNSFVMassTimeDerivative : public LinearFVElementalKernel
{
public:
  static InputParameters validParams();

  LinearWCNSFVMassTimeDerivative(const InputParameters & params);

  virtual Real computeMatrixContribution() override;
  virtual Real computeRightHandSideContribution() override;

protected:
  /// The coefficient eps * psi * w0 / dt multiplying the pressure in the linearized storage term
  Real pressureCoefficient() const;

  /// The stored density, whose time derivative is the discrete d(rho)/dt of the storage terms
  const Moose::Functor<Real> & _rho;
  /// The derivative of the density with respect to the pressure, psi
  const Moose::Functor<Real> & _drho_dp;
  /// The porosity
  const Moose::Functor<Real> & _eps;
  /// The time integrator of the pressure system, providing w0 / dt
  const TimeIntegrator & _time_integrator;
};
