//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosKernel.h"

using Real3 = Moose::Kokkos::Real3;

class KokkosConvection : public Moose::Kokkos::Kernel
{
public:
  static InputParameters validParams();

  KokkosConvection(const InputParameters & parameters);

  template <typename Derived>
  KOKKOS_FUNCTION Real computeQpResidualValue(const unsigned int qp, AssemblyDatum & datum) const;
  template <typename Derived>
  KOKKOS_FUNCTION Real3 computeQpJacobianValueGrad(const unsigned int qp,
                                                   AssemblyDatum & datum) const;

private:
  const Real3 _velocity;
};

template <typename Derived>
KOKKOS_FUNCTION Real
KokkosConvection::computeQpResidualValue(const unsigned int qp, AssemblyDatum & datum) const
{
  return _velocity * _grad_u(datum, qp);
}

template <typename Derived>
KOKKOS_FUNCTION Real3
KokkosConvection::computeQpJacobianValueGrad(const unsigned int /* qp */,
                                             AssemblyDatum & /* datum */) const
{
  return _velocity;
}
