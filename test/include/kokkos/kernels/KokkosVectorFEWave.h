//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosVectorKernel.h"
#include "KokkosParsedFunction.h"

class KokkosVectorFEWave : public Moose::Kokkos::VectorKernel
{
public:
  static InputParameters validParams();

  KokkosVectorFEWave(const InputParameters & parameters);

  template <typename Derived>
  KOKKOS_FUNCTION Moose::Kokkos::Real3 computeQpResidualCurl(const unsigned int qp,
                                                             AssemblyDatum & datum) const;
  template <typename Derived>
  KOKKOS_FUNCTION Moose::Kokkos::Real3 computeQpResidualValue(const unsigned int qp,
                                                              AssemblyDatum & datum) const;

  template <typename Derived>
  KOKKOS_FUNCTION Real computeQpJacobianCurlCurl(const unsigned int qp,
                                                 AssemblyDatum & datum) const;
  template <typename Derived>
  KOKKOS_FUNCTION Real computeQpJacobianValueValue(const unsigned int qp,
                                                   AssemblyDatum & datum) const;

protected:
  const bool _has_y_ffn;
  const bool _has_z_ffn;
  Moose::Kokkos::ReferenceWrapper<const KokkosParsedFunction> _x_ffn;
  Moose::Kokkos::ReferenceWrapper<const KokkosParsedFunction> _y_ffn;
  Moose::Kokkos::ReferenceWrapper<const KokkosParsedFunction> _z_ffn;
};

template <typename Derived>
KOKKOS_FUNCTION Moose::Kokkos::Real3
KokkosVectorFEWave::computeQpResidualCurl(const unsigned int qp, AssemblyDatum & datum) const
{
  return _curl_u(datum, qp);
}

template <typename Derived>
KOKKOS_FUNCTION Moose::Kokkos::Real3
KokkosVectorFEWave::computeQpResidualValue(const unsigned int qp, AssemblyDatum & datum) const
{
  const auto & x_ffn = static_cast<const KokkosParsedFunction &>(_x_ffn);
  const auto & y_ffn = static_cast<const KokkosParsedFunction &>(_y_ffn);
  const auto & z_ffn = static_cast<const KokkosParsedFunction &>(_z_ffn);
  const auto p = datum.q_point(qp);
  const Moose::Kokkos::Real3 forcing(
      x_ffn.value(_t, p), _has_y_ffn ? y_ffn.value(_t, p) : 0, _has_z_ffn ? z_ffn.value(_t, p) : 0);

  return _u(datum, qp) - forcing;
}

template <typename Derived>
KOKKOS_FUNCTION Real
KokkosVectorFEWave::computeQpJacobianCurlCurl(const unsigned int /* qp */,
                                              AssemblyDatum & /* datum */) const
{
  return 1;
}

template <typename Derived>
KOKKOS_FUNCTION Real
KokkosVectorFEWave::computeQpJacobianValueValue(const unsigned int /* qp */,
                                                AssemblyDatum & /* datum */) const
{
  return 1;
}
