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
 * Penalizes the jump r = u - C v between an array variable u on the primary side and an array
 * variable v on the secondary side. C is a coupling matrix with one row per primary component and
 * one column per neighbor component, so the two sides can have different numbers of components. The
 * residual is s*p*r on the primary side and -s*p*C^T r on the secondary side. The penalty scale
 * s = 1 + w + sum_k z_k depends on an optional standard variable w evaluated on the primary side
 * and an optional array variable z evaluated on the secondary side, which are not coupled through
 * the interface.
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

  /// Standard variable w evaluated on the primary side, nullptr if not coupled
  const VariableValue * const _primary_coupled;
  /// Variable number of w, invalid_uint if not coupled
  const unsigned int _primary_coupled_num;

  /// Array variable z evaluated on the secondary side, nullptr if not coupled
  const ArrayVariableValue * const _secondary_coupled;
  /// Variable number of z, invalid_uint if not coupled
  const unsigned int _secondary_coupled_num;

private:
  /// Penalty scale s = 1 + w + sum_k z_k at the current quadrature point
  Real penaltyScale() const;
};
