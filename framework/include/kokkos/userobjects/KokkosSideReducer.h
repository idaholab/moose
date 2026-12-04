//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosReducerBase.h"

#include "BoundaryRestrictableRequired.h"

namespace Moose::Kokkos
{

class SideReducer : public ReducerBase, public ::BoundaryRestrictableRequired
{
public:
  static InputParameters validParams();

  SideReducer(const MooseObject * moose_object);

  /**
   * Copy constructor for parallel dispatch
   */
  SideReducer(const SideReducer & object);

  virtual ThreadID numReducerThreads() const override { return numKokkosBoundarySides(); }

  /**
   * The parallel computation entry function called by Kokkos
   */
  template <typename Derived, bool displaced>
  KOKKOS_FUNCTION void operator()(DeformationLoop<ReducerLoop, displaced>,
                                  const ThreadID tid,
                                  const Derived & reducer,
                                  Real * result) const;
};

template <typename Derived, bool displaced>
KOKKOS_FUNCTION void
SideReducer::operator()(DeformationLoop<ReducerLoop, displaced>,
                        const ThreadID tid,
                        const Derived & reducer,
                        Real * result) const
{
  auto [elem, side] = kokkosBoundaryElementSideID(tid);

  Datum datum(
      elem, side, kokkosAssembly(), kokkosSystems(), _deformation, std::bool_constant<displaced>{});

  reducer.template reduce<Derived>(datum, result);
}

} // namespace Moose::Kokkos
