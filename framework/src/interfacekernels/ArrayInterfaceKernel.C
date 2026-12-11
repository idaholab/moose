//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ArrayInterfaceKernel.h"

#include "Assembly.h"

InputParameters
ArrayInterfaceKernel::validParams()
{
  return ArrayInterfaceKernelBase::validParams();
}

ArrayInterfaceKernel::ArrayInterfaceKernel(const InputParameters & parameters)
  : ArrayInterfaceKernelBase(parameters),
    _neighbor_var(getArrayNeighborVariable()),
    _neighbor_count(_neighbor_var.count()),
    _neighbor_value(_is_implicit ? _neighbor_var.slnNeighbor() : _neighbor_var.slnOldNeighbor()),
    _grad_neighbor_value(_is_implicit ? _neighbor_var.gradSlnNeighbor()
                                      : _neighbor_var.gradSlnOldNeighbor()),
    _phi_neighbor(_assembly.phiFaceNeighbor(_neighbor_var)),
    _grad_phi_neighbor(_assembly.gradPhiFaceNeighbor(_neighbor_var)),
    _test_neighbor(_neighbor_var.phiFaceNeighbor()),
    _grad_test_neighbor(_neighbor_var.gradPhiFaceNeighbor()),
    _array_grad_test_neighbor(_neighbor_var.arrayGradPhiFaceNeighbor())
{
}

const ArrayMooseVariable &
ArrayInterfaceKernel::getArrayNeighborVariable() const
{
  const auto * const var = dynamic_cast<const ArrayMooseVariable *>(getFieldVar("neighbor_var", 0));
  if (!var || coupledComponents("neighbor_var") > 1)
    paramError("neighbor_var",
               "Only a single array variable can be given as the neighbor variable");
  return *var;
}
