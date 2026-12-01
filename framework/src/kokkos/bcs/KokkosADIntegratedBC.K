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
  return params;
}

ADIntegratedBC::ADIntegratedBC(const InputParameters & parameters)
  : IntegratedBCBase(parameters, Moose::VarFieldType::VAR_FIELD_STANDARD)
{
  addMooseVariableDependency(_vars);
}

void
ADIntegratedBC::initialSetup()
{
  IntegratedBCBase::initialSetup();

  _max_ad_slots = DispatcherRegistry::getProperty("max_ad_slots", type());
  _ad_setup.assign(*this, _kokkos_var, _max_ad_slots, kokkosMesh());
  _ad_slots = _ad_setup.tables();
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
  const auto n_items = numKokkosBoundarySides();
  const auto max_qps = kokkosAssembly().getMaxQpsPerSide();

  // A residual alone needs no derivatives, so it evaluates the hooks with plain reals
  if (!_computing_jacobian)
  {
    if (!_residual_dispatcher)
      _residual_dispatcher = DispatcherRegistry::build<ResidualLoop>(this, type());

    dispatchADTeams(*_residual_dispatcher, n_items, max_qps, 0, _ad_slots);
  }
  else
  {
    if (!_residual_and_jacobian_dispatcher)
      _residual_and_jacobian_dispatcher =
          DispatcherRegistry::build<ResidualAndJacobianLoop>(this, type());

    dispatchADTeams(*_residual_and_jacobian_dispatcher, n_items, max_qps, _max_ad_slots, _ad_slots);
  }
}

} // namespace Moose::Kokkos
