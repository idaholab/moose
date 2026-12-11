//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ArrayInterfaceKernel.h"

/**
 * Penalizes the jump r = u - C v between an array variable u on the primary side and the neighbor
 * components v on the secondary side, which are an array variable or several standard variables.
 * C is a coupling matrix with one row per primary component and one column per neighbor
 * component, so the two sides can have different numbers of components. The residual is p*r on
 * the primary side and -p*C^T r on the secondary side.
 */
class ArrayPenaltyInterface : public ArrayInterfaceKernel
{
public:
  static InputParameters validParams();

  ArrayPenaltyInterface(const InputParameters & parameters);

protected:
  virtual void computeQpResidual(Moose::DGResidualType type, RealEigenVector & residual) override;
  virtual RealEigenMatrix computeQpArrayOffDiagJacobian(Moose::DGJacobianType type,
                                                        const MooseVariableFEBase & jvar) override;

  /// Penalty coefficient
  const Real _penalty;

  /// Coupling matrix C mapping the neighbor components onto the primary components
  const RealEigenMatrix _coupling;
};
