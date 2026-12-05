//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosVectorTimeKernel.h"

class KokkosVectorTimeDerivative : public Moose::Kokkos::VectorTimeKernel
{
public:
  static InputParameters validParams();

  KokkosVectorTimeDerivative(const InputParameters & parameters);

  /**
   * Compute the diagonal Jacobian. With lumping, each entry adds to the diagonal of its row.
   */
  template <typename Derived, typename Team>
  KOKKOS_FUNCTION void computeJacobianInternal(const Derived & kernel,
                                               const Team & team,
                                               const Moose::Kokkos::ElemThreads & elem_threads,
                                               bool active,
                                               AssemblyDatum & datum) const;

  template <typename Derived>
  KOKKOS_FUNCTION Moose::Kokkos::Real3 precomputeQpResidualValue(const unsigned int qp,
                                                                 AssemblyDatum & datum) const;
  template <typename Derived>
  KOKKOS_FUNCTION Moose::Kokkos::Real3 precomputeQpJacobianValue(const unsigned int j,
                                                                 const unsigned int qp,
                                                                 AssemblyDatum & datum) const;

protected:
  const bool _lumping;
};

template <typename Derived, typename Team>
KOKKOS_FUNCTION void
KokkosVectorTimeDerivative::computeJacobianInternal(const Derived & kernel,
                                                    const Team & team,
                                                    const Moose::Kokkos::ElemThreads & elem_threads,
                                                    const bool active,
                                                    AssemblyDatum & datum) const
{
  using namespace Moose::Kokkos;

  const auto scaling_factor = kokkosSystem(datum.sys()).getVariableScalingFactor(datum.ivar());

  assemblePrecomputedTerms<PrecomputeFamily::Jacobian, true>(
      kernel,
      team,
      elem_threads,
      _precompute_layout,
      active,
      datum,
      [&](const Real local_ke, const unsigned int i, const unsigned int j)
      {
        accumulateTaggedElementalMatrix(local_ke * scaling_factor,
                                        datum.elem().id,
                                        i,
                                        _lumping ? i : j,
                                        datum.jvar(),
                                        datum.comp());
      });
}

template <typename Derived>
KOKKOS_FUNCTION Moose::Kokkos::Real3
KokkosVectorTimeDerivative::precomputeQpResidualValue(const unsigned int qp,
                                                      AssemblyDatum & datum) const
{
  return _u_dot(datum, qp);
}

template <typename Derived>
KOKKOS_FUNCTION Moose::Kokkos::Real3
KokkosVectorTimeDerivative::precomputeQpJacobianValue(const unsigned int j,
                                                      const unsigned int qp,
                                                      AssemblyDatum & datum) const
{
  return _phi(datum, j, qp) * _du_dot_du;
}
