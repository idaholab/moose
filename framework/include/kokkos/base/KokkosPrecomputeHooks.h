//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosPrecomputeHookTraits.h"
#include "KokkosVariableValue.h"
#include "KokkosDispatcher.h"

namespace Moose::Kokkos
{

/**
 * The per-quadrature-point coefficients of the precompute hooks of one assembled quantity,
 * transformed for contraction with the test functions
 */
template <typename Coefficient, typename GradCoefficient>
struct PrecomputedTerms
{
  /// Coefficient of the test function value
  Coefficient value;
  /// Gradient coefficient pulled back to the reference element, for contraction with the
  /// reference test function gradient
  GradCoefficient grad;
  /// Coefficient of the test function curl
  Coefficient curl;
};

/**
 * Coefficient types and gradient pull-backs of the field types assembled by precompute residual
 * objects
 */
///@{
template <bool is_vector>
struct PrecomputeField;

template <>
struct PrecomputeField<false>
{
  using Coefficient = Real;
  using GradCoefficient = Real3;

  /**
   * Pull a gradient coefficient back to the reference element, so that its product with the
   * reference test function gradient equals its product with the physical one
   */
  KOKKOS_FUNCTION static Real3 pullBack(const Real3 & grad, AssemblyDatum & datum, unsigned int qp)
  {
    return datum.dxi_dx(qp).transpose() * grad;
  }
};

template <>
struct PrecomputeField<true>
{
  using Coefficient = Real3;
  using GradCoefficient = Real33;

  KOKKOS_FUNCTION static Real33
  pullBack(const Real33 & grad, AssemblyDatum & datum, unsigned int qp)
  {
    return grad * datum.dxi_dx(qp);
  }
};
///@}

/**
 * Gather the JxW-weighted coefficients of one assembled quantity at a quadrature point. Each of
 * the callables value, grad, and curl invokes the corresponding hook and is called only when the
 * object defines that hook.
 */
template <bool is_vector,
          bool has_value,
          bool has_grad,
          bool has_curl,
          typename Value,
          typename Grad,
          typename Curl>
KOKKOS_FUNCTION auto
precomputeTerms(AssemblyDatum & datum, const unsigned int qp, Value value, Grad grad, Curl curl)
{
  using Field = PrecomputeField<is_vector>;

  PrecomputedTerms<typename Field::Coefficient, typename Field::GradCoefficient> terms{};

  const auto JxW = datum.JxW(qp);

  if constexpr (has_value)
    terms.value = JxW * value();
  if constexpr (has_grad)
    terms.grad = Field::pullBack(JxW * grad(), datum, qp);
  if constexpr (has_curl)
    terms.curl = JxW * curl();

  return terms;
}

/**
 * Hook invocations of each assembled quantity, gathered into precomputed terms
 */
///@{
template <bool is_vector, typename Object>
KOKKOS_FUNCTION auto
precomputeResidualTerms(const Object & object, AssemblyDatum & datum, const unsigned int qp)
{
  return precomputeTerms<is_vector,
                         has_precomputeQpResidualValue_v<Object>,
                         has_precomputeQpResidualGrad_v<Object>,
                         has_precomputeQpResidualCurl_v<Object>>(
      datum,
      qp,
      [&]()
      {
        if constexpr (has_precomputeQpResidualValue_v<Object>)
          return object.template precomputeQpResidualValue<Object>(qp, datum);
      },
      [&]()
      {
        if constexpr (has_precomputeQpResidualGrad_v<Object>)
          return object.template precomputeQpResidualGrad<Object>(qp, datum);
      },
      [&]()
      {
        if constexpr (has_precomputeQpResidualCurl_v<Object>)
          return object.template precomputeQpResidualCurl<Object>(qp, datum);
      });
}

template <bool is_vector, typename Object>
KOKKOS_FUNCTION auto
precomputeJacobianTerms(const Object & object,
                        AssemblyDatum & datum,
                        const unsigned int j,
                        const unsigned int qp)
{
  return precomputeTerms<is_vector,
                         has_precomputeQpJacobianValue_v<Object>,
                         has_precomputeQpJacobianGrad_v<Object>,
                         has_precomputeQpJacobianCurl_v<Object>>(
      datum,
      qp,
      [&]()
      {
        if constexpr (has_precomputeQpJacobianValue_v<Object>)
          return object.template precomputeQpJacobianValue<Object>(j, qp, datum);
      },
      [&]()
      {
        if constexpr (has_precomputeQpJacobianGrad_v<Object>)
          return object.template precomputeQpJacobianGrad<Object>(j, qp, datum);
      },
      [&]()
      {
        if constexpr (has_precomputeQpJacobianCurl_v<Object>)
          return object.template precomputeQpJacobianCurl<Object>(j, qp, datum);
      });
}
template <bool is_vector, typename Object>
KOKKOS_FUNCTION auto
precomputeOffDiagJacobianTerms(const Object & object,
                               AssemblyDatum & datum,
                               const unsigned int j,
                               const unsigned int qp)
{
  const auto jvar = datum.jvar();

  return precomputeTerms<is_vector,
                         has_precomputeQpOffDiagJacobianValue_v<Object>,
                         has_precomputeQpOffDiagJacobianGrad_v<Object>,
                         has_precomputeQpOffDiagJacobianCurl_v<Object>>(
      datum,
      qp,
      [&]()
      {
        if constexpr (has_precomputeQpOffDiagJacobianValue_v<Object>)
          return object.template precomputeQpOffDiagJacobianValue<Object>(j, jvar, qp, datum);
      },
      [&]()
      {
        if constexpr (has_precomputeQpOffDiagJacobianGrad_v<Object>)
          return object.template precomputeQpOffDiagJacobianGrad<Object>(j, jvar, qp, datum);
      },
      [&]()
      {
        if constexpr (has_precomputeQpOffDiagJacobianCurl_v<Object>)
          return object.template precomputeQpOffDiagJacobianCurl<Object>(j, jvar, qp, datum);
      });
}

template <bool is_vector, typename Object>
KOKKOS_FUNCTION auto
precomputeOffDiagJacobianScalarTerms(const Object & object,
                                     AssemblyDatum & datum,
                                     const unsigned int j,
                                     const unsigned int qp)
{
  const auto jvar = datum.jvar();

  return precomputeTerms<is_vector,
                         has_precomputeQpOffDiagJacobianScalarValue_v<Object>,
                         has_precomputeQpOffDiagJacobianScalarGrad_v<Object>,
                         has_precomputeQpOffDiagJacobianScalarCurl_v<Object>>(
      datum,
      qp,
      [&]()
      {
        if constexpr (has_precomputeQpOffDiagJacobianScalarValue_v<Object>)
          return object.template precomputeQpOffDiagJacobianScalarValue<Object>(j, jvar, qp, datum);
      },
      [&]()
      {
        if constexpr (has_precomputeQpOffDiagJacobianScalarGrad_v<Object>)
          return object.template precomputeQpOffDiagJacobianScalarGrad<Object>(j, jvar, qp, datum);
      },
      [&]()
      {
        if constexpr (has_precomputeQpOffDiagJacobianScalarCurl_v<Object>)
          return object.template precomputeQpOffDiagJacobianScalarCurl<Object>(j, jvar, qp, datum);
      });
}
///@}

/**
 * Get the tensor C with C : A = f . curl(A) for the curl of a vector field formed from its gradient
 * A, so that a curl coefficient f can be contracted with a gradient
 * @param f The curl coefficient
 * @param dim The mesh dimension
 */
KOKKOS_INLINE_FUNCTION Real33
curlCoefficientAsGradient(const Real3 & f, const unsigned int dim)
{
  Real33 C;

  if (dim == 2)
  {
    C(1, 0) = f(2);
    C(0, 1) = -f(2);
  }
  else if (dim == 3)
  {
    C(2, 1) = f(0);
    C(1, 2) = -f(0);
    C(0, 2) = f(1);
    C(2, 0) = -f(1);
    C(1, 0) = f(2);
    C(0, 1) = -f(2);
  }

  return C;
}

/**
 * Get the precomputed terms of one hook family at a quadrature point
 * @param j The trial function DOF index, which the residual family ignores
 */
template <PrecomputeFamily family, bool is_vector, typename Object>
KOKKOS_FUNCTION auto
precomputeFamilyTerms(const Object & object,
                      AssemblyDatum & datum,
                      [[maybe_unused]] const unsigned int j,
                      const unsigned int qp)
{
  if constexpr (family == PrecomputeFamily::Residual)
    return precomputeResidualTerms<is_vector>(object, datum, qp);
  else if constexpr (family == PrecomputeFamily::Jacobian)
    return precomputeJacobianTerms<is_vector>(object, datum, j, qp);
  else if constexpr (family == PrecomputeFamily::OffDiagJacobian)
    return precomputeOffDiagJacobianTerms<is_vector>(object, datum, j, qp);
  else
    return precomputeOffDiagJacobianScalarTerms<is_vector>(object, datum, j, qp);
}

/**
 * Layout of the scratch memory of one element or side of a precompute assembly. For a chunk of
 * quadrature points, the scratch holds at [qp][t][j] the stored terms t of trial function j: the
 * value coefficient, followed by the gradient coefficient pulled back to the reference element.
 * The gradient coefficient of a vector object absorbs its curl coefficient, so that the
 * contraction reads no geometry.
 */
struct PrecomputeScratchLayout
{
  /**
   * Get the number of reals stored per quadrature point. The count is coprime with the shared
   * memory bank row, so that the stores of the quadrature points of an element or side fall in
   * distinct banks.
   */
  KOKKOS_FUNCTION unsigned int qpSize() const { return shmemBankStride(size * max_jdofs); }
  /**
   * Get the number of reals of the scratch of an element or side
   */
  KOKKOS_FUNCTION unsigned int elemReals() const { return qp_chunk * qpSize(); }
  /**
   * Get the number of bytes of scratch memory per team
   * @param team_elems The number of elements or sides of the team
   */
  std::size_t bytes(const unsigned int team_elems) const
  {
    return ::Kokkos::View<Real *, ::Kokkos::DefaultExecutionSpace::scratch_memory_space>::
        shmem_size(team_elems * elemReals());
  }

  /// Maximum number of quadrature points of an element or side
  unsigned int max_qps = 0;
  /// Number of stored terms per quadrature point and trial function (precompute_stored_size)
  unsigned int size = 0;
  /// Maximum number of trial function DOFs of an element or side, one for the residual
  unsigned int max_jdofs = 1;
  /// Number of quadrature points per chunk
  unsigned int qp_chunk = 0;
  /// Number of threads that share the quadrature point sum of one entry
  unsigned int slices = 1;
  /// Number of element threads of the launch
  unsigned int elem_threads = 0;
  /// Number of teams per block of one variable component and one column variable
  ThreadID block_teams = 1;
};

/**
 * Contract the stored terms of one trial function at a quadrature point with test function i
 * @param terms The first stored term of the trial function
 * @param stride The distance between two stored terms
 */
template <bool is_vector, bool has_value, bool has_grad>
KOKKOS_FUNCTION Real
contractStoredTerms(const Real * const terms,
                    const unsigned int stride,
                    AssemblyDatum & datum,
                    const unsigned int i,
                    const unsigned int qp)
{
  // The gradient coefficient follows the value coefficient
  constexpr unsigned int t = has_value ? (is_vector ? 3 : 1) : 0;
  Real result = 0;

  if constexpr (has_value)
  {
    if constexpr (!is_vector)
      result += terms[0] * VariableTestValue()(datum, i, qp);
    else
    {
      const auto psi = VectorVariableTestValue()(datum, i, qp);
      for (unsigned int a = 0; a < 3; ++a)
        result += terms[a * stride] * psi(a);
    }
  }

  if constexpr (has_grad)
  {
    if constexpr (!is_vector)
    {
      const auto & grad = VariableTestGradient().reference(datum, i, qp);
      for (unsigned int a = 0; a < 3; ++a)
        result += terms[(t + a) * stride] * grad(a);
    }
    else
    {
      const auto & grad = VectorVariableTestGradient().reference(datum, i, qp);
      for (unsigned int a = 0; a < 3; ++a)
        for (unsigned int b = 0; b < 3; ++b)
          result += terms[(t + 3 * a + b) * stride] * grad(a, b);
    }
  }

  return result;
}

/**
 * Assemble one hook family of a precompute object on one element or side of a team:
 *
 *   K_ij = sum_qp (f_value(j) . psi_i + f_grad(j) : grad_xi psi_i)
 *
 * where f_grad is the JxW-weighted gradient coefficient pulled back to the reference element.
 * Stage 1 evaluates the hooks once per quadrature point and trial function, one thread per
 * quadrature point, so that each thread maps the geometry of its quadrature point once. Stage 2
 * contracts the stored terms with the test functions, one thread per entry (i, j), or several per
 * entry over slices of the quadrature points when the element threads outnumber the entries.
 * @tparam family The hook family. The residual family has one trial function, j = 0.
 * @param object The residual object of the final derived type
 * @param team The team handle
 * @param elem_threads The element threads of the thread
 * @param layout The scratch layout of the dispatch
 * @param active Whether the element threads assemble their element or side. Element threads that
 * do not still reach the team barriers.
 * @param datum The AssemblyDatum object of the thread
 * @param accumulate The callable accumulating an entry (i, j)
 */
template <PrecomputeFamily family,
          bool is_vector,
          typename Object,
          typename Team,
          typename Accumulate>
KOKKOS_FUNCTION void
assemblePrecomputedTerms(const Object & object,
                         const Team & team,
                         const ElemThreads & elem_threads,
                         const PrecomputeScratchLayout & layout,
                         const bool active,
                         AssemblyDatum & datum,
                         Accumulate accumulate)
{
  using Hooks = PrecomputeFamilyHooks<family, Object>;
  constexpr bool has_value = Hooks::value;
  constexpr bool has_grad = Hooks::grad || Hooks::curl;
  // The gradient coefficient follows the value coefficient
  constexpr unsigned int t = has_value ? (is_vector ? 3 : 1) : 0;
  static_assert(is_vector || !Hooks::curl, "Only vector objects assemble a curl coefficient.");
  KOKKOS_ASSERT(layout.size == (precompute_stored_size<is_vector, family, Object>));

  const auto elem_reals = layout.elemReals();
  ::Kokkos::
      View<Real *, ExecSpace::scratch_memory_space, ::Kokkos::MemoryTraits<::Kokkos::Unmanaged>>
          team_scratch(team.team_scratch(0), elem_threads.count() * elem_reals);
  Real * const scratch = &team_scratch(elem_threads.index() * elem_reals);

  const auto n_qps = datum.n_qps();
  const auto n_idofs = datum.n_idofs();
  const auto n_jdofs = family == PrecomputeFamily::Residual ? 1u : datum.n_jdofs();
  const auto n_entries = n_idofs * n_jdofs;
  const auto stride = layout.max_jdofs;
  const auto qp_size = layout.qpSize();
  const auto chunk = layout.qp_chunk;
  const auto n_slices = layout.slices;
  KOKKOS_ASSERT(chunk > 0);
  KOKKOS_ASSERT(n_jdofs <= stride);
  KOKKOS_ASSERT(n_slices == 1 || n_entries * n_slices <= elem_threads.size());
  // Every element or side runs the same number of chunks, so that the team barriers match
  const auto n_chunks = (layout.max_qps + chunk - 1) / chunk;

  // With several slices, each thread sums one entry over its slice of every chunk
  Real partial = 0;

  for (unsigned int ch = 0; ch < n_chunks; ++ch)
  {
    const auto qp_begin = ch * chunk;
    const auto n_chunk_qps = qp_begin < n_qps ? ::Kokkos::min(chunk, n_qps - qp_begin) : 0u;

    // Stage 1: each thread evaluates its quadrature points with its own datum, whose geometry cache
    // is thread-private
    if (active)
      for (unsigned int q = elem_threads.rank(); q < n_chunk_qps; q += elem_threads.size())
      {
        const auto qp = qp_begin + q;

        for (unsigned int j = 0; j < n_jdofs; ++j)
        {
          const auto terms = precomputeFamilyTerms<family, is_vector>(object, datum, j, qp);
          Real * const T = scratch + q * qp_size + j;

          if constexpr (has_value)
          {
            if constexpr (!is_vector)
              T[0] = terms.value;
            else
              for (unsigned int a = 0; a < 3; ++a)
                T[a * stride] = terms.value(a);
          }

          if constexpr (has_grad)
          {
            if constexpr (!is_vector)
              for (unsigned int a = 0; a < 3; ++a)
                T[(t + a) * stride] = terms.grad(a);
            else
            {
              // C : grad psi = f_curl . curl psi, with the gradient pulled back like f_grad
              auto grad = terms.grad;
              if constexpr (Hooks::curl)
                grad += curlCoefficientAsGradient(terms.curl, datum.assembly().getDimension()) *
                        datum.dxi_dx(qp);

              for (unsigned int a = 0; a < 3; ++a)
                for (unsigned int b = 0; b < 3; ++b)
                  T[(t + 3 * a + b) * stride] = grad(a, b);
            }
          }
        }

        // No later quadrature point of this thread reuses the transformation, and stage 2 reads
        // only reference test functions, so the cached geometry must not stay live
        datum.resetTransform();
      }
    team.team_barrier();

    // Stage 2: contract with the test functions
    auto contract = [&](const unsigned int i, const unsigned int j, const unsigned int q)
    {
      return contractStoredTerms<is_vector, has_value, has_grad>(
          scratch + q * qp_size + j, stride, datum, i, qp_begin + q);
    };

    if (active && n_chunk_qps)
    {
      if (n_slices == 1)
        for (unsigned int k = elem_threads.rank(); k < n_entries; k += elem_threads.size())
        {
          const auto i = k / n_jdofs;
          const auto j = k % n_jdofs;
          Real local = 0;

          for (unsigned int q = 0; q < n_chunk_qps; ++q)
            local += contract(i, j, q);

          accumulate(local, i, j);
        }
      else if (elem_threads.rank() < n_entries * n_slices)
      {
        const auto k = elem_threads.rank() % n_entries;
        for (unsigned int q = elem_threads.rank() / n_entries; q < n_chunk_qps; q += n_slices)
          partial += contract(k / n_jdofs, k % n_jdofs, q);
      }
    }

    // The next chunk, or the partial sums, overwrite the scratch
    if (ch + 1 < n_chunks || n_slices > 1)
      team.team_barrier();
  }

  // The slice count is uniform over the dispatch, so all element threads of a team reach the
  // barrier
  if (n_slices > 1)
  {
    if (active && elem_threads.rank() < n_entries * n_slices)
      scratch[elem_threads.rank()] = partial;
    team.team_barrier();

    if (active)
      for (unsigned int k = elem_threads.rank(); k < n_entries; k += elem_threads.size())
      {
        Real local = 0;
        for (unsigned int s = 0; s < n_slices; ++s)
          local += scratch[s * n_entries + k];

        accumulate(local, k / n_jdofs, k % n_jdofs);
      }
  }
}

} // namespace Moose::Kokkos
