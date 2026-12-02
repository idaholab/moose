//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosKernelValue.h"

/**
 * Implements a source term proportional to the value of a coupled variable. Weak form: $(\\psi_i,
 * -\\sigma v)$.
 */
class KokkosCoupledForce : public Moose::Kokkos::KernelValue
{
public:
  static InputParameters validParams();

  KokkosCoupledForce(const InputParameters & parameters);

  template <typename Derived>
  KOKKOS_FUNCTION Real precomputeQpResidual(const unsigned int qp, AssemblyDatum & datum) const;
  template <typename Derived>
  KOKKOS_FUNCTION Real precomputeQpOffDiagJacobian(const unsigned int j,
                                                   const unsigned int jvar,
                                                   const unsigned int qp,
                                                   AssemblyDatum & datum) const;

private:
  /// Coupled variable number
  const unsigned int _v_var;
  /// Coupled variable
  const Moose::Kokkos::VariableValue _v;
  /// Multiplier for the coupled force term
  const Real _coef;
};

template <typename Derived>
KOKKOS_FUNCTION Real
KokkosCoupledForce::precomputeQpResidual(const unsigned int qp, AssemblyDatum & datum) const
{
  return -_coef * _v(datum, qp);
}

template <typename Derived>
KOKKOS_FUNCTION Real
KokkosCoupledForce::precomputeQpOffDiagJacobian(const unsigned int j,
                                                const unsigned int jvar,
                                                const unsigned int qp,
                                                AssemblyDatum & datum) const
{
  if (jvar == _v_var)
    return -_coef * _phi(datum, j, qp);

  return 0;
}
