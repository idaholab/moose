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

#include "BlockRestrictable.h"

namespace Moose::Kokkos
{

class ElementReducer : public ReducerBase, public ::BlockRestrictable
{
public:
  static InputParameters validParams();

  ElementReducer(const MooseObject * object);

  /**
   * Copy constructor for parallel dispatch
   */
  ElementReducer(const ElementReducer & object);

  virtual ThreadID numReducerThreads() const override { return numKokkosBlockElements(); }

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
ElementReducer::operator()(DeformationLoop<ReducerLoop, displaced>,
                           const ThreadID tid,
                           const Derived & reducer,
                           Real * result) const
{
  auto elem = kokkosBlockElementID(tid);

  Datum datum(elem,
              libMesh::invalid_uint,
              kokkosAssembly(),
              kokkosSystems(),
              _deformation,
              std::bool_constant<displaced>{});

  reducer.template reduce<Derived>(datum, result);
}

} // namespace Moose::Kokkos
