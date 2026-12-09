//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "KokkosADIntegratedBC.h"

namespace Moose::Kokkos
{

InputParameters
ADIntegratedBC::validParams()
{
  InputParameters params = IntegratedBCBase::validParams();
  params += LocalParallelInterface::validParams();
  return params;
}

ADIntegratedBC::ADIntegratedBC(const InputParameters & parameters)
  : IntegratedBCBase(parameters, Moose::VarFieldType::VAR_FIELD_STANDARD),
    LocalParallelInterface(this),
    _test(),
    _grad_test(),
    _phi(),
    _grad_phi(),
    _u(_kokkos_var),
    _grad_u(_kokkos_var)
{
  addMooseVariableDependency(_vars);
}

void
ADIntegratedBC::computeResidual()
{
  _computing_residual = true;
  _computing_jacobian = false;

  dispatch();
}

void
ADIntegratedBC::computeJacobian()
{
  _computing_residual = false;
  _computing_jacobian = true;

  dispatch();
}

void
ADIntegratedBC::computeResidualAndJacobian()
{
  _computing_residual = true;
  _computing_jacobian = true;

  dispatch();
}

void
ADIntegratedBC::dispatch()
{
  _thread.resize(_computing_jacobian ? _num_local_jacobian_threads : _num_local_residual_threads,
                 _vars.size(),
                 numKokkosBoundarySides());

  Policy policy(0, _thread.size());

  if (!_residual_dispatcher)
    _residual_dispatcher = DispatcherRegistry::build<ResidualLoop>(this, type());

  _residual_dispatcher->parallelFor(policy);
}

} // namespace Moose::Kokkos
