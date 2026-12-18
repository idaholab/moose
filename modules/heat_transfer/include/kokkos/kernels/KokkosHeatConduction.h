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

/**
 * Kokkos kernel for a heat conduction term with an isotropic conductivity
 */
class KokkosHeatConduction : public Moose::Kokkos::Kernel
{
  using Real3 = Moose::Kokkos::Real3;

public:
  static InputParameters validParams();

  KokkosHeatConduction(const InputParameters & parameters);

  template <typename Derived>
  KOKKOS_FUNCTION Real3 computeQpResidualGrad(const unsigned int qp, AssemblyDatum & datum) const;
  template <typename Derived>
  KOKKOS_FUNCTION Real computeQpJacobianGradGrad(const unsigned int qp,
                                                 AssemblyDatum & datum) const;
  template <typename Derived>
  KOKKOS_FUNCTION Real3 computeQpJacobianGradValue(const unsigned int qp,
                                                   AssemblyDatum & datum) const;

private:
  Moose::Kokkos::MaterialProperty<Real> _thermal_conductivity;
  Moose::Kokkos::MaterialProperty<Real> _d_thermal_conductivity_dT;
};

template <typename Derived>
KOKKOS_FUNCTION Moose::Kokkos::Real3
KokkosHeatConduction::computeQpResidualGrad(const unsigned int qp, AssemblyDatum & datum) const
{
  return _thermal_conductivity(datum, qp) * _grad_u(datum, qp);
}

template <typename Derived>
KOKKOS_FUNCTION Real
KokkosHeatConduction::computeQpJacobianGradGrad(const unsigned int qp, AssemblyDatum & datum) const
{
  return _thermal_conductivity(datum, qp);
}

template <typename Derived>
KOKKOS_FUNCTION Moose::Kokkos::Real3
KokkosHeatConduction::computeQpJacobianGradValue(const unsigned int qp, AssemblyDatum & datum) const
{
  if (_d_thermal_conductivity_dT)
    return _d_thermal_conductivity_dT(datum, qp) * _grad_u(datum, qp);
  return Real3(0);
}
