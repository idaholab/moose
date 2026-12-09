//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosADResidualObject.h"
#include "KokkosPrecomputeHookTraits.h"
#include "KokkosDispatcher.h"

namespace Moose::Kokkos
{

/**
 * Layout of the scratch memory of one element or side of a pointwise AD assembly. At each
 * quadrature point the scratch holds the JxW-weighted residual coefficients of the test function
 * value and of its reference gradient, followed by their derivatives with respect to each slot:
 *
 *   [qp][0]                  f_value
 *   [qp][1 .. 3]             f_grad, mapped to the reference element
 *   [qp][4 (1 + s)]          d f_value / d slot s
 *   [qp][4 (1 + s) + 1 .. 3] d f_grad / d slot s
 *
 * The gradient coefficient is contracted with the reference test function gradient, so that the
 * variation of the test function gradient with the displacements is carried by the derivatives of
 * the mapped coefficient. The derivatives with respect to a gradient slot block are mapped to the
 * reference element as well, so that they contract with the reference trial function gradient.
 *
 * The Jacobian contraction follows, in four planes, one per entry of a term set. For a chunk of
 * quadrature points and one column variable, plane t holds at [qp][j] the derivatives of entry t
 * contracted with the slot quantities of trial function j.
 */
struct ADScratchLayout
{
  /// Number of reals per term set: one value coefficient and three gradient components
  static constexpr unsigned int term_size = 4;

  /**
   * Get the number of reals stored per quadrature point. The count is coprime with the shared
   * memory bank row, so that the stores of the quadrature points of a warp fall in distinct banks.
   * @param slots The number of derivative slots
   */
  KOKKOS_FUNCTION static constexpr unsigned int qpSize(unsigned int slots);

  /**
   * Get the offset of the Jacobian contraction planes within the scratch of an element or side
   */
  KOKKOS_FUNCTION unsigned int jacobianOffset() const { return max_qps * qpSize(slots); }
  /**
   * Get the number of reals of one Jacobian contraction plane
   */
  KOKKOS_FUNCTION unsigned int jacobianPlane() const { return qp_chunk * max_jdofs; }
  /**
   * Get the number of reals of the scratch of an element or side
   */
  KOKKOS_FUNCTION unsigned int elemReals() const
  {
    return jacobianOffset() + term_size * jacobianPlane();
  }
  /**
   * Get the number of bytes of scratch memory per team
   * @param team_elems The number of elements or sides of the team
   */
  std::size_t bytes(unsigned int team_elems) const
  {
    return ::Kokkos::View<Real *, ::Kokkos::DefaultExecutionSpace::scratch_memory_space>::
        shmem_size(team_elems * elemReals());
  }

  /// Maximum number of quadrature points of an element or side
  unsigned int max_qps = 0;
  /// Number of derivative slots
  unsigned int slots = 0;
  /// Maximum number of DOFs of a column variable, or zero without a Jacobian contraction
  unsigned int max_jdofs = 0;
  /// Number of quadrature points per chunk of the Jacobian contraction
  unsigned int qp_chunk = 0;
  /// Number of threads that share the quadrature point sum of one residual test function
  unsigned int residual_slices = 1;
  /// Number of element threads of the launch
  unsigned int elem_threads = 0;
  /// Number of teams per block of one component of the residual variable
  ThreadID block_teams = 1;
};

KOKKOS_FUNCTION constexpr unsigned int
ADScratchLayout::qpSize(const unsigned int slots)
{
  // The derivative terms hold an even count of reals, so padding the value terms pads the whole
  // count. The padding then folds into the constant term of the address arithmetic.
  static_assert(term_size % 2 == 0, "The term set must hold an even number of reals");
  return term_size * slots + shmemBankStride(term_size);
}

/**
 * Partition of a team of a pointwise AD assembly by element or side, with the element threads of
 * the scratch layout. The league holds one block of teams per component of the residual variable,
 * so that the component is uniform across a team.
 */
class ADElemThreads : public ElemThreads
{
public:
  /**
   * Constructor
   * @param team The team handle
   * @param layout The scratch layout of the dispatch
   * @param n_items The number of elements or sides of the dispatch
   */
  template <typename Team>
  KOKKOS_FUNCTION
  ADElemThreads(const Team & team, const ADScratchLayout & layout, const ThreadID n_items)
    : ElemThreads(team, layout.elem_threads, n_items, team.league_rank() % layout.block_teams),
      _comp(team.league_rank() / layout.block_teams)
  {
  }

  /**
   * Get the component of the residual variable of the team
   */
  KOKKOS_FUNCTION unsigned int comp() const { return _comp; }

private:
  /// Component of the residual variable of the team
  const unsigned int _comp;
};

/**
 * View of the per-team scratch memory of a pointwise AD element or side assembly
 */
using ADScratchView = ::Kokkos::
    View<Real *, ExecSpace::scratch_memory_space, ::Kokkos::MemoryTraits<::Kokkos::Unmanaged>>;

/**
 * Store a residual coefficient and its slot derivatives into scratch
 * @param scratch The scratch entries of the quadrature point
 * @param offset The offset of the coefficient within a term set
 * @param coef The JxW-weighted coefficient
 */
template <unsigned int slots>
KOKKOS_FUNCTION void
storeADCoefficient(Real * scratch, const unsigned int offset, const DenseADReal<slots> & coef)
{
  scratch[offset] = denseADValue(coef);

  for (unsigned int s = 0; s < slots; ++s)
    scratch[ADScratchLayout::term_size * (1 + s) + offset] = denseADDerivative(coef, s);
}

/**
 * Detection of the residual hooks of a pointwise AD residual object for the AD datum of an
 * instantiation. The hooks take the datum type, from which they read the number of derivative
 * slots, so the detection tests the datum type of the instantiation it serves.
 */
///@{
template <typename Object, typename ADDatum, typename = void>
struct HasADResidualValue : std::false_type
{
};
template <typename Object, typename ADDatum>
struct HasADResidualValue<
    Object,
    ADDatum,
    std::void_t<
        decltype(std::declval<const Object &>().template precomputeQpResidualValue<Object, ADDatum>(
            0u, std::declval<ADDatum &>()))>> : std::true_type
{
};
template <typename Object, typename ADDatum, typename = void>
struct HasADResidualGrad : std::false_type
{
};
template <typename Object, typename ADDatum>
struct HasADResidualGrad<
    Object,
    ADDatum,
    std::void_t<
        decltype(std::declval<const Object &>().template precomputeQpResidualGrad<Object, ADDatum>(
            0u, std::declval<ADDatum &>()))>> : std::true_type
{
};
///@}

/**
 * Whether the residual hooks of a pointwise AD residual object contribute term t of a term set:
 * the value coefficient (t = 0) or a component of the gradient coefficient (t = 1, 2, 3). The term
 * of an absent hook is zero, so the residual contraction skips it. The scratch still holds every
 * term, which the Jacobian contraction reads.
 */
template <typename Object, typename ADDatum>
KOKKOS_INLINE_FUNCTION constexpr bool
hasADTerm(const unsigned int t)
{
  return t == 0 ? HasADResidualValue<Object, ADDatum>::value
                : HasADResidualGrad<Object, ADDatum>::value;
}

/**
 * Evaluate the residual hooks of a pointwise AD residual object at one quadrature point and store
 * the JxW-weighted coefficients and their derivatives with respect to the true slots into scratch.
 * The instantiation carrying the displacement derivatives evaluates the hooks with intermediate
 * dual slots and maps their derivatives to the true slots with the chain rule.
 * @param object The residual object of the final derived type
 * @param ad_datum The AD datum of the thread
 * @param table The slot table of the residual variable
 * @param true_slots The number of true slots of the scratch layout
 * @param qp The local quadrature point index
 * @param scratch The scratch entries of the quadrature point
 * @tparam ADDatum The AD datum type, which fixes the number of derivative slots and whether they
 * are intermediate slots
 *
 * The function is force-inlined, together with its caller ResidualObject::assembleADTerms. A
 * separate device function would take the AD datum by reference and place it in local memory.
 */
template <typename Object, typename ADDatum>
KOKKOS_FORCEINLINE_FUNCTION void
evaluateADTerms(const Object & object,
                ADDatum & ad_datum,
                const ADSlotTable & table,
                const unsigned int true_slots,
                const unsigned int qp,
                Real * scratch)
{
  constexpr auto term_size = ADScratchLayout::term_size;
  constexpr auto slots = ADDatum::slots;
  static_assert(HasADResidualValue<Object, ADDatum>::value ||
                    HasADResidualGrad<Object, ADDatum>::value,
                "A Kokkos AD kernel or integrated BC must define precomputeQpResidualValue() or "
                "precomputeQpResidualGrad() with the signature documented in KokkosADKernel.h.");

  // Each call visits a new quadrature point, so the cache of the previous one is never read again
  ad_datum.resetTransform();

  // The chain record holds the plain values of the intermediate slots at this quadrature point
  if constexpr (ADDatum::chained)
    ad_datum.chain() = ADChainRecord<slots>{};

  // The coefficients are linear in JxW and in the map to the reference element, whose variation
  // with the displacements the displaced instantiation adds after the hooks
  const Real JxW = ad_datum.JxW(qp);
  const auto & dxi_dx = ad_datum.dxi_dx(qp);

  // An absent hook contributes zero coefficients
  DenseADReal<slots> f[term_size] = {0, 0, 0, 0};
  [[maybe_unused]] Real3 grad;

  if constexpr (HasADResidualValue<Object, ADDatum>::value)
    f[0] = JxW * object.template precomputeQpResidualValue<Object, ADDatum>(qp, ad_datum);

  if constexpr (HasADResidualGrad<Object, ADDatum>::value)
  {
    DenseADReal3<slots> g = object.template precomputeQpResidualGrad<Object, ADDatum>(qp, ad_datum);
    for (unsigned int k = 0; k < 3; ++k)
      g(k) = JxW * g(k);
    const DenseADReal3<slots> mapped = dxi_dx.transpose() * g;

    for (unsigned int k = 0; k < 3; ++k)
    {
      f[1 + k] = mapped(k);
      grad(k) = denseADValue(g(k));
    }
  }

  if constexpr (!ADDatum::chained)
    for (unsigned int t = 0; t < term_size; ++t)
      storeADCoefficient<slots>(scratch, t, f[t]);
  else
  {
    Real coef[term_size];
    for (unsigned int t = 0; t < term_size; ++t)
    {
      coef[t] = denseADValue(f[t]);
      scratch[t] = coef[t];
    }

    for (unsigned int i = term_size; i < term_size * (1 + true_slots); ++i)
      scratch[i] = 0;

    auto add = [&](const unsigned int t, const unsigned int slot, const Real d)
    { scratch[term_size * (1 + slot) + t] += d; };

    ad_datum.chainDerivatives(qp, f, add);
    ad_datum.geometryDerivatives(qp, coef, grad, add);
  }

  // A gradient slot holds a component of the gradient on the reference configuration, whose
  // variation with a DOF is the reference trial function gradient mapped by dxi/dx. Applying the
  // map to the derivatives once per quadrature point lets them contract with the reference trial
  // function gradient directly.
  if constexpr (slots > 0)
  {
    const auto & reference_dxi_dx = ad_datum.reference_dxi_dx(qp);

    for (unsigned int b = 0; b < table.numBlocks(); ++b)
      if (const auto & block = table.block(b); block.gradient)
        for (unsigned int t = 0; t < term_size; ++t)
        {
          Real * d = scratch + term_size * (1 + block.first) + t;
          const Real d0 = d[0];
          const Real d1 = d[term_size];
          const Real d2 = d[2 * term_size];

          for (unsigned int m = 0; m < 3; ++m)
            d[m * term_size] = d0 * reference_dxi_dx(0, m) + d1 * reference_dxi_dx(1, m) +
                               d2 * reference_dxi_dx(2, m);
        }
  }
}

/**
 * Contract the coefficients of one term set at a quadrature point with a shape function. The
 * shape function value and gradient are callables, so that the terms of an absent hook read
 * neither the scratch nor the shape function.
 * @param terms The term set: value coefficient followed by the gradient coefficient
 * @param phi The callable returning the shape function value
 * @param grad_phi The callable returning the shape function gradient matching the gradient
 * coefficient
 */
template <typename Object, typename ADDatum, typename Phi, typename GradPhi>
KOKKOS_FORCEINLINE_FUNCTION Real
contractADTerms(const Real * terms, Phi && phi, GradPhi && grad_phi)
{
  Real result = 0;
  if constexpr (hasADTerm<Object, ADDatum>(0))
    result += terms[0] * phi();
  if constexpr (hasADTerm<Object, ADDatum>(1))
  {
    const Real3 g = grad_phi();
    for (unsigned int k = 0; k < 3; ++k)
      result += terms[1 + k] * g(k);
  }
  return result;
}

} // namespace Moose::Kokkos
