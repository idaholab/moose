//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ArrayInterfaceKernelBase.h"

/**
 * ArrayInterfaceKernel is responsible for interfacing physics of array variables across
 * subdomains. Both the primary and the neighbor variables must be array variables.
 */
class ArrayInterfaceKernel : public ArrayInterfaceKernelBase
{
public:
  static InputParameters validParams();

  ArrayInterfaceKernel(const InputParameters & parameters);

  /// The neighbor variable that this interface kernel operates on
  virtual const ArrayMooseVariable & neighborVariable() const override { return _neighbor_var; }

protected:
  /// Coupled neighbor array variable
  const ArrayMooseVariable & _neighbor_var;

  /// Number of components of the neighbor array variable
  const unsigned int _neighbor_count;

  /// Coupled neighbor variable value
  const ArrayVariableValue & _neighbor_value;

  /// Coupled neighbor variable gradient
  const ArrayVariableGradient & _grad_neighbor_value;

  /// Side neighbor shape function.
  const ArrayVariablePhiValue & _phi_neighbor;

  /// Gradient of side neighbor shape function
  const ArrayVariablePhiGradient & _grad_phi_neighbor;

  /// Side neighbor test function
  const ArrayVariableTestValue & _test_neighbor;

  /// Gradient of side neighbor test function
  const ArrayVariableTestGradient & _grad_test_neighbor;
  /// Gradient of side neighbor test function viewed as Eigen vectors, see _array_grad_test
  const MappedArrayVariablePhiGradient & _array_grad_test_neighbor;

private:
  /// The single array variable in 'neighbor_var'
  const ArrayMooseVariable & getArrayNeighborVariable() const;
};
