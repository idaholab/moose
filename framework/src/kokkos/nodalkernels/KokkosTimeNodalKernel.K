//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "KokkosTimeNodalKernel.h"

namespace Moose::Kokkos
{

InputParameters
TimeNodalKernel::validParams()
{
  InputParameters params = NodalKernel::validParams();

  params.set<MultiMooseEnum>("vector_tags") = "time";
  params.set<MultiMooseEnum>("matrix_tags") = "system time";

  return params;
}

TimeNodalKernel::TimeNodalKernel(const InputParameters & parameters)
  : NodalKernel(parameters),
    _u_dot(_vars, Moose::SOLUTION_DOT_TAG, true),
    _du_dot_du(_kokkos_var.components())
{
}

TimeNodalKernel::TimeNodalKernel(const TimeNodalKernel & object)
  : NodalKernel(object), _u_dot(object._u_dot), _du_dot_du(object._du_dot_du)
{
  // TODO: We want to use Array<Scalar<const Real>> for _du_dot_du so that it is automatically
  // synchronized, but currently there is an NVCC bug preventing it

  // Array variable components share the du_dot_du of the array variable, which the system stores
  // under the number of the first component
  for (const auto comp : make_range(_kokkos_var.components()))
  {
    const auto & var = *_kokkos_var.mooseVar(comp);
    _du_dot_du[comp] = var.sys().duDotDu(var.number());
  }

  _du_dot_du.copyToDevice();
}

} // namespace Moose::Kokkos
