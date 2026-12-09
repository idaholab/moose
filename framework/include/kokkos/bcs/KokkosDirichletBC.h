//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosDirichletBCBase.h"

template <bool is_ad>
class KokkosDirichletBCTempl : public Moose::Kokkos::DirichletBCBaseTempl<is_ad>
{
public:
  static InputParameters validParams();

  KokkosDirichletBCTempl(const InputParameters & parameters);

  template <typename Derived>
  KOKKOS_FUNCTION auto computeValue(const unsigned int qp, AssemblyDatum & datum) const;

protected:
  const Moose::Kokkos::Scalar<const Real> _value;
};

template <bool is_ad>
template <typename Derived>
KOKKOS_FUNCTION auto
KokkosDirichletBCTempl<is_ad>::computeValue(const unsigned int /* qp */,
                                            AssemblyDatum & /* datum */) const
{
  if constexpr (is_ad)
    return Moose::Kokkos::DenseADReal<Derived::max_ad_slots>(_value);
  else
    return Real(_value);
}

typedef KokkosDirichletBCTempl<false> KokkosDirichletBC;
typedef KokkosDirichletBCTempl<true> KokkosADDirichletBC;
