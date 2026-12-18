//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosIntegratedBC.h"

class KokkosNeumannBC : public Moose::Kokkos::IntegratedBC
{
public:
  static InputParameters validParams();

  KokkosNeumannBC(const InputParameters & parameters);

  template <typename Derived>
  KOKKOS_FUNCTION Real computeQpResidualValue(const unsigned int, AssemblyDatum &) const;

protected:
  /// Value of grad(u) on the boundary (controllable)
  const Moose::Kokkos::Scalar<const Real> _value;
};

template <typename Derived>
KOKKOS_FUNCTION Real
KokkosNeumannBC::computeQpResidualValue(const unsigned int, AssemblyDatum &) const
{
  return -_value;
}
