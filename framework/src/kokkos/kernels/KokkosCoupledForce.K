//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "KokkosCoupledForce.h"

registerKokkosResidualObject("MooseApp", KokkosCoupledForce);

InputParameters
KokkosCoupledForce::validParams()
{
  InputParameters params = Moose::Kokkos::Kernel::validParams();

  params.addClassDescription("Implements a source term proportional to the value of a coupled "
                             "variable. Weak form: $(\\psi_i, -\\sigma v)$.");
  params.addRequiredCoupledVar("v", "The coupled variable which provides the force");
  params.addParam<Real>(
      "coef", 1.0, "Coefficent ($\\sigma$) multiplier for the coupled force term.");

  return params;
}

KokkosCoupledForce::KokkosCoupledForce(const InputParameters & parameters)
  : Moose::Kokkos::Kernel(parameters),
    _v_var(coupled("v")),
    _v(kokkosCoupledValue("v")),
    _coef(getParam<Real>("coef"))
{
  for (const auto var : _vars)
    if (var->number() == _v_var)
      paramError(
          "v", "Coupled variable 'v' needs to be different from variable with KokkosCoupledForce.");
}
