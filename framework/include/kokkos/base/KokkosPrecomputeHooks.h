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
 * Test function quantities of the field types assembled by precompute residual objects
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
  KOKKOS_FUNCTION static Real
  value(const Real coef, AssemblyDatum & datum, unsigned int i, unsigned int qp)
  {
    return coef * VariableTestValue()(datum, i, qp);
  }
  KOKKOS_FUNCTION static Real
  grad(const Real3 & coef, AssemblyDatum & datum, unsigned int i, unsigned int qp)
  {
    return coef * VariableTestGradient().reference(datum, i, qp);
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
  KOKKOS_FUNCTION static Real
  value(const Real3 & coef, AssemblyDatum & datum, unsigned int i, unsigned int qp)
  {
    return coef * VectorVariableTestValue()(datum, i, qp);
  }
  KOKKOS_FUNCTION static Real
  grad(const Real33 & coef, AssemblyDatum & datum, unsigned int i, unsigned int qp)
  {
    return coef.contract(VectorVariableTestGradient().reference(datum, i, qp));
  }
  KOKKOS_FUNCTION static Real
  curl(const Real3 & coef, AssemblyDatum & datum, unsigned int i, unsigned int qp)
  {
    return coef * VectorVariableTestCurl()(datum, i, qp);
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
 * Contract precomputed coefficients with the test functions of one test function DOF
 */
template <bool is_vector, bool has_value, bool has_grad, bool has_curl, typename Terms>
KOKKOS_FUNCTION Real
contractTerms(const Terms & terms,
              AssemblyDatum & datum,
              const unsigned int i,
              const unsigned int qp)
{
  using Field = PrecomputeField<is_vector>;

  Real result = 0;

  if constexpr (has_value)
    result += Field::value(terms.value, datum, i, qp);
  if constexpr (has_grad)
    result += Field::grad(terms.grad, datum, i, qp);
  if constexpr (has_curl)
    result += Field::curl(terms.curl, datum, i, qp);

  return result;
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
 * Variation -(grad_x w) e_c (x) h of the gradient of a field on the configuration along a
 * displacement of component c with shape function gradient h
 * @param e_c The unit vector of the displacement component
 */
///@{
KOKKOS_INLINE_FUNCTION Real3
displacementGradientVariation(const Real3 & grad, const Real3 & e_c, const Real3 & h)
{
  return -(grad * e_c) * h;
}
KOKKOS_INLINE_FUNCTION Real33
displacementGradientVariation(const Real33 & grad, const Real3 & e_c, const Real3 & h)
{
  const auto grad_c = grad * e_c;
  Real33 variation;

  for (unsigned int a = 0; a < 3; ++a)
    for (unsigned int b = 0; b < 3; ++b)
      variation(a, b) = -grad_c(a) * h(b);

  return variation;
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
 * Gather the JxW-weighted coefficients of the variation of the residual of a precompute object
 * posed on the current configuration along a displacement degree of freedom, the shape function
 * phi_j of displacement component c. With h = grad_x phi_j, the framework supplies the variations
 * of the configuration,
 *
 *   d(grad_x w) = -(grad_x w) e_c (x) h,   d(JxW) = JxW (h_c + phi_j (grad_x log rho)_c)
 *
 * on elements, where rho is the coordinate transform factor, and d(JxW) loses the normal part
 * n_c (n . h) of h_c on sides. Values do not vary. The variations of the coefficients follow from
 * the Jacobian hooks of the object evaluated along d(grad_x u) and the off-diagonal hooks along
 * d(grad_x v) for each coupled field variable v, through a replacement of the trial function. The
 * variation of the test function gradient contributes -(f_grad h) (x) e_c to the gradient
 * coefficient, and that of the test function curl, which is formed from the gradient, contributes
 * through the tensor C of the curl coefficient with C : grad = f_curl . curl. The quadrature point
 * x = X + u moves by dx = phi_j e_c, and on sides the normal n = F^{-T} N / |F^{-T} N| varies by
 * dn = -n_c (h - (n . h) n); the position and normal Jacobian hooks of the object contract these
 * with the derivatives of its coefficients.
 *
 * The variation is linear in (phi_j, h), because the Jacobian, position, and normal Jacobian hooks
 * are linear in their trial function and variation arguments. This function therefore evaluates it
 * at a quadrature point along the four directions (phi, h) = (1, 0) and (0, M e_b) for b = 0, 1, 2,
 * where M maps reference gradients to the configuration, and the assembly combines the results for
 * each column (see assembleDisplacementJacobian()). The residual hooks and the gradient of the
 * residual variable do not depend on the direction, so they are evaluated once. A hook whose
 * argument vanishes along a direction is skipped: the position hooks along h, and the normal and
 * Jacobian hooks along phi.
 *
 * The function is force-inlined, together with its caller assembleDisplacementJacobian(). The
 * compiler declines to inline them because of their size. A separate device function would take
 * the datum by reference and place it in local memory.
 * @param c The displacement component
 * @param qp The local quadrature point index
 * @param store The callable receiving the direction index d and the terms along it
 */
template <bool is_vector, typename Object, typename Store>
KOKKOS_FORCEINLINE_FUNCTION void
precomputeDisplacementJacobianTerms(const Object & object,
                                    AssemblyDatum & datum,
                                    const unsigned int c,
                                    const unsigned int qp,
                                    Store store)
{
  using Field = PrecomputeField<is_vector>;
  using Coefficient = typename Field::Coefficient;
  using GradCoefficient = typename Field::GradCoefficient;
  using Terms = PrecomputedTerms<Coefficient, GradCoefficient>;

  // The hooks receive a placeholder column index; the trial function they read is replaced
  const unsigned int j = 0;
  const auto JxW = datum.JxW(qp);

  const auto sys = datum.sys();
  const auto tag = datum.tag();
  const auto & system = datum.system(sys);
  const auto & assembly = datum.assembly();

  // The normal varies with the displacements, so the hooks must not read it while they are
  // differentiated. The framework reads it first.
  const Real3 n = datum.isSide() ? NormalAccessor()(datum, qp) : Real3(0);

  // The component enters through its unit vector only. A runtime component index into a small
  // array would place the array, and the datum that holds it, in local memory.
  Real3 e_c = 0;
  constexprIndex<3>(c, [&](auto i) { e_c(i) = 1; });

  datum.displacementVariation(
      true, has_normal_jacobian_hook<Object>, has_position_jacobian_hook<Object>);

  Coefficient f_value = 0, f_curl = 0;
  GradCoefficient f_grad = 0;

  if constexpr (has_precomputeQpResidualValue_v<Object>)
    f_value = object.template precomputeQpResidualValue<Object>(qp, datum);
  if constexpr (has_precomputeQpResidualGrad_v<Object>)
    f_grad = object.template precomputeQpResidualGrad<Object>(qp, datum);
  if constexpr (has_precomputeQpResidualCurl_v<Object>)
    f_curl = object.template precomputeQpResidualCurl<Object>(qp, datum);

  // Combine the variations of the measure and the coefficients into the terms of one direction
  auto combine = [&](const Real dmeasure,
                     const Coefficient & df_value,
                     const GradCoefficient & df_grad,
                     const Coefficient & df_curl,
                     const GradCoefficient & test_variation)
  {
    Terms terms{};
    terms.value = JxW * (dmeasure * f_value + df_value);

    GradCoefficient grad = dmeasure * f_grad;
    grad += df_grad;
    grad += test_variation;
    terms.grad = Field::pullBack(JxW * grad, datum, qp);

    if constexpr (is_vector)
      terms.curl = JxW * (dmeasure * f_curl + df_curl);

    return terms;
  };

  // Direction (1, 0): the quadrature point moves by dx = e_c, and the normal and the field
  // gradients do not vary
  {
    const auto & dx = e_c;

    Coefficient df_value = 0, df_curl = 0;
    GradCoefficient df_grad = 0;

    if constexpr (has_precomputeQpPositionJacobianValue_v<Object>)
      df_value += object.template precomputeQpPositionJacobianValue<Object>(dx, qp, datum);
    if constexpr (has_precomputeQpPositionJacobianGrad_v<Object>)
      df_grad += object.template precomputeQpPositionJacobianGrad<Object>(dx, qp, datum);
    if constexpr (has_precomputeQpPositionJacobianCurl_v<Object>)
      df_curl += object.template precomputeQpPositionJacobianCurl<Object>(dx, qp, datum);

    store(0u,
          combine(datum.grad_log_coord(qp) * e_c, df_value, df_grad, df_curl, GradCoefficient(0)));
  }

  // The test functions match the residual variable, so its gradient has the test function type
  using FieldGradient = std::conditional_t<is_vector, Real33, Real3>;
  KOKKOS_ASSERT(assembly.isVectorFEType(system.getFETypeID(datum.ivar())) == is_vector);
  [[maybe_unused]] FieldGradient grad_u = 0;
  if constexpr (has_jacobian_hook<Object>)
  {
    if constexpr (is_vector)
      grad_u = datum.vectorGradient(sys, datum.ivar(), tag, qp);
    else
      grad_u = datum.gradient(sys, datum.ivar(), tag, qp);
  }

  // Directions (0, h) with h = M e_b
  for (unsigned int b = 0; b < 3; ++b)
  {
    Real3 h;
    {
      const auto & M = datum.dxi_dx(qp);
      constexprIndex<3>(b, [&](auto e) { h = M.col(e); });
    }

    Real dmeasure = h * e_c;
    Real3 dn = 0;

    if (datum.isSide())
    {
      const auto n_c = n * e_c;
      dmeasure -= n_c * (n * h);
      dn = -n_c * (h - (n * h) * n);
    }

    Coefficient df_value = 0, df_curl = 0;
    GradCoefficient df_grad = 0;

    if (datum.isSide())
    {
      if constexpr (has_precomputeQpNormalJacobianValue_v<Object>)
        df_value += object.template precomputeQpNormalJacobianValue<Object>(dn, qp, datum);
      if constexpr (has_precomputeQpNormalJacobianGrad_v<Object>)
        df_grad += object.template precomputeQpNormalJacobianGrad<Object>(dn, qp, datum);
      if constexpr (has_precomputeQpNormalJacobianCurl_v<Object>)
        df_curl += object.template precomputeQpNormalJacobianCurl<Object>(dn, qp, datum);
    }

    // Replace the trial function of a variable by the variation of its gradient
    AssemblyDatum::TrialOverride trial{0, Real3(0), Real3(0), Real33(0)};
    if constexpr (is_vector)
      trial.vector_grad_phi = displacementGradientVariation(grad_u, e_c, h);
    else
      trial.grad_phi = displacementGradientVariation(grad_u, e_c, h);

    datum.trialOverride(&trial);

    if constexpr (has_precomputeQpJacobianValue_v<Object>)
      df_value += object.template precomputeQpJacobianValue<Object>(j, qp, datum);
    if constexpr (has_precomputeQpJacobianGrad_v<Object>)
      df_grad += object.template precomputeQpJacobianGrad<Object>(j, qp, datum);
    if constexpr (has_precomputeQpJacobianCurl_v<Object>)
      df_curl += object.template precomputeQpJacobianCurl<Object>(j, qp, datum);

    if constexpr (has_offdiag_jacobian_hook<Object>)
    {
      const auto & coupling = system.getFieldCoupling(datum.ivar());

      for (unsigned int k = 0; k < coupling.size(); ++k)
      {
        const auto v = coupling[k];

        if (!system.isVariableActive(v, datum.subdomain()))
          continue;

        trial = {0, Real3(0), Real3(0), Real33(0)};
        if (assembly.isVectorFEType(system.getFETypeID(v)))
          trial.vector_grad_phi =
              displacementGradientVariation(datum.vectorGradient(sys, v, tag, qp), e_c, h);
        else
          trial.grad_phi = displacementGradientVariation(datum.gradient(sys, v, tag, qp), e_c, h);

        if constexpr (has_precomputeQpOffDiagJacobianValue_v<Object>)
          df_value += object.template precomputeQpOffDiagJacobianValue<Object>(j, v, qp, datum);
        if constexpr (has_precomputeQpOffDiagJacobianGrad_v<Object>)
          df_grad += object.template precomputeQpOffDiagJacobianGrad<Object>(j, v, qp, datum);
        if constexpr (has_precomputeQpOffDiagJacobianCurl_v<Object>)
          df_curl += object.template precomputeQpOffDiagJacobianCurl<Object>(j, v, qp, datum);
      }
    }

    datum.trialOverride(nullptr);

    // Variation of the test function gradient, and of the test function curl expressed through
    // the gradient
    GradCoefficient test_variation = 0;

    if constexpr (!is_vector)
      test_variation = -(f_grad * h) * e_c;
    else
    {
      const auto f_h = f_grad * h + curlCoefficientAsGradient(f_curl, assembly.getDimension()) * h;

      for (unsigned int a = 0; a < 3; ++a)
        for (unsigned int k = 0; k < 3; ++k)
          test_variation(a, k) = -f_h(a) * e_c(k);
    }

    store(1 + b, combine(dmeasure, df_value, df_grad, df_curl, test_variation));
  }

  datum.displacementVariation(false, false, false);
}

/**
 * Layout of the scratch memory of one element or side of the displacement Jacobian of a precompute
 * object.
 * One dispatch assembles the displacement components that share a finite element type. For a
 * chunk of quadrature points, the scratch holds at [qp][s][d][i] the coefficients of the variation
 * along direction d of the s-th component of the dispatch, contracted with test function i (see
 * precomputeDisplacementJacobianTerms() for the directions). Stage 1 of the assembly gives each
 * pair (qp, s) its own thread.
 */
struct DisplacementScratchLayout
{
  /// Number of directions of the variation
  static constexpr unsigned int num_directions = 4;
  /// Maximum number of displacement components
  static constexpr unsigned int max_components = 3;
  /// Largest tile size of stage 2, see assembleDisplacementJacobian(). Each tile size up to this
  /// one has its own kernel, because a kernel holds the registers of its largest tile.
  static constexpr unsigned int max_tile = 3;

  /**
   * Get the number of reals stored per pair of a quadrature point and a component. The count is
   * coprime with the shared memory bank row, so that the stores of the pairs of an element or side
   * fall in distinct banks.
   */
  KOKKOS_FUNCTION unsigned int pairSize() const
  {
    return shmemBankStride(num_directions * max_idofs);
  }
  /**
   * Get the number of reals of the scratch of an element or side
   */
  KOKKOS_FUNCTION unsigned int elemReals() const { return qp_chunk * components * pairSize(); }
  /**
   * Get the number of threads that one element or side needs, one per pair of a quadrature point
   * and a component
   */
  KOKKOS_FUNCTION unsigned int threads() const { return components * max_qps; }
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
  /// Maximum number of test function DOFs of an element or side
  unsigned int max_idofs = 0;
  /// Number of quadrature points per chunk
  unsigned int qp_chunk = 0;
  /// Number of displacement components of the dispatch
  unsigned int components = 0;
  /// Number of element threads of the launch
  unsigned int elem_threads = 0;
  /// Displacement components of the dispatch
  unsigned int component[max_components] = {};
  /// Number of teams per block of one component of the residual variable
  ThreadID block_teams = 1;
};

/**
 * Assemble the Jacobian of a precompute object posed on the current configuration with respect to
 * the displacement components of a dispatch on one element or side of a team. With
 * h = M ref_j the gradient of the displacement shape function on the configuration, the linearity
 * of the variation T(phi_j, h) of precomputeDisplacementJacobianTerms() gives
 *
 *   T(phi_j, h) = phi_j T(1, 0) + sum_b ref_jb T(0, M e_b)
 *
 * Stage 1 evaluates the four directions once per quadrature point and component and contracts each
 * with the test functions. Stage 2 combines them for each entry (i, j) and component c with the
 * reference shape function and gradient of column j, which the components share:
 *
 *   J^c_ij = sum_qp (phi_j D^c_0i + sum_b ref_jb D^c_(1 + b)i)
 *
 * @tparam tile The number of test functions and of trial functions of the tile of entries that one
 * thread assembles in stage 2. Each scratch load feeds this number of trial functions, and each
 * shape function load feeds this number of test functions.
 * @param object The residual object of the final derived type
 * @param team The team handle
 * @param elem_threads The element threads of the thread
 * @param layout The scratch layout of the dispatch
 * @param active Whether the element threads assemble their element or side. Element threads that
 * do not still reach the team barriers.
 * @param datum The AssemblyDatum object of the thread, whose column variable is a displacement
 * component of the dispatch
 * @param accumulate The callable accumulating an entry (i, j) of the local matrix of a column
 * variable
 *
 * The function is force-inlined, together with precomputeDisplacementJacobianTerms().
 */
template <bool is_vector, unsigned int tile, typename Object, typename Team, typename Accumulate>
KOKKOS_FORCEINLINE_FUNCTION void
assembleDisplacementJacobian(const Object & object,
                             const Team & team,
                             const ElemThreads & elem_threads,
                             const DisplacementScratchLayout & layout,
                             const bool active,
                             AssemblyDatum & datum,
                             Accumulate accumulate)
{
  constexpr auto max_components = DisplacementScratchLayout::max_components;

  const auto elem_reals = layout.elemReals();
  ::Kokkos::
      View<Real *, ExecSpace::scratch_memory_space, ::Kokkos::MemoryTraits<::Kokkos::Unmanaged>>
          team_scratch(team.team_scratch(0), elem_threads.count() * elem_reals);
  Real * const scratch = &team_scratch(elem_threads.index() * elem_reals);

  const auto & assembly = datum.assembly();
  const auto & system = datum.system(datum.sys());
  const auto & disp = datum.deformation().displacements();
  const auto & elem = datum.elem();
  const auto side = datum.side();
  const auto jfe = datum.jfe();
  const auto n_qps = datum.n_qps();
  const auto n_idofs = datum.n_idofs();
  const auto n_jdofs = datum.n_jdofs();
  const auto n_components = layout.components;
  const auto pair_size = layout.pairSize();
  const auto stride = layout.max_idofs;
  const auto chunk = layout.qp_chunk;
  KOKKOS_ASSERT(chunk > 0);
  KOKKOS_ASSERT(n_components > 0 && n_components <= max_components);
  // Every element or side runs the same number of chunks, so that the team barriers match
  const auto n_chunks = (layout.max_qps + chunk - 1) / chunk;

  // The layout is a member of the functor, and a runtime index into it could copy the functor to
  // local memory
  auto component = [&](const unsigned int s)
  {
    unsigned int c = 0;
    constexprIndex<max_components>(s, [&](auto t) { c = layout.component[t]; });
    return c;
  };
  // A component that is inactive on the subdomain has no Jacobian block there
  auto component_active = [&](const unsigned int s)
  { return active && system.isVariableActive(disp.var(component(s)), elem.subdomain); };

  for (unsigned int ch = 0; ch < n_chunks; ++ch)
  {
    const auto qp_begin = ch * chunk;
    const auto n_chunk_qps = qp_begin < n_qps ? ::Kokkos::min(chunk, n_qps - qp_begin) : 0u;

    // Stage 1: each thread evaluates its pairs of a quadrature point and a component with its own
    // datum, whose geometry cache and trial function replacement are thread-private
    if (active)
      for (unsigned int p = elem_threads.rank(); p < n_chunk_qps * n_components;
           p += elem_threads.size())
      {
        const auto q = p / n_components;
        const auto s = p % n_components;
        if (!component_active(s))
          continue;

        const auto qp = qp_begin + q;
        Real * const D = scratch + p * pair_size;

        precomputeDisplacementJacobianTerms<is_vector>(
            object,
            datum,
            component(s),
            qp,
            [&](const unsigned int d, const auto & terms)
            {
              for (unsigned int i = 0; i < n_idofs; ++i)
                D[d * stride + i] =
                    contractTerms<is_vector, true, true, is_vector>(terms, datum, i, qp);
            });

        // No later pair of this thread reuses the transformation, and stage 2 reads only reference
        // shape functions, so the cached geometry must not stay live
        datum.resetTransform();
      }
    team.team_barrier();

    // Stage 2: each thread combines the directions for a tile of entries (i, j) and all components.
    // A scratch load then feeds every trial function of the tile, and a shape function load feeds
    // every test function of the tile. A tile at the end of a row or column clamps its loads to the
    // last test or trial function and skips its entries outside the local matrix.
    constexpr auto r = tile;
    const auto n_jtiles = (n_jdofs + r - 1) / r;
    const auto n_tiles = (n_idofs + r - 1) / r * n_jtiles;
    if (active && n_chunk_qps)
      for (unsigned int k = elem_threads.rank(); k < n_tiles; k += elem_threads.size())
      {
        const auto i0 = k / n_jtiles * r;
        const auto j0 = k % n_jtiles * r;
        Real local_ke[max_components][r][r] = {};

        for (unsigned int q = 0; q < n_chunk_qps; ++q)
        {
          const auto qp = qp_begin + q;
          Real phi[r];
          Real3 ref[r];
          constexprFor<r>(
              [&](auto b)
              {
                const auto j = ::Kokkos::min(j0 + b, n_jdofs - 1);
                phi[b] = side == libMesh::invalid_uint
                             ? assembly.getPhi(elem.subdomain, elem.type, jfe)(j, qp)
                             : assembly.getPhiFace(elem.subdomain, elem.type, jfe)(side)(j, qp);
                ref[b] = side == libMesh::invalid_uint
                             ? assembly.getGradPhi(elem.subdomain, elem.type, jfe)(j, qp)
                             : assembly.getGradPhiFace(elem.subdomain, elem.type, jfe)(side)(j, qp);
              });

          // Compile-time component and tile indices keep the sums in registers
          constexprFor<max_components>(
              [&](auto s)
              {
                if (s < n_components)
                  constexprFor<r>(
                      [&](auto a)
                      {
                        const auto i = ::Kokkos::min(i0 + a, n_idofs - 1);
                        const Real * const D = scratch + (q * n_components + s) * pair_size + i;
                        const Real D0 = D[0], D1 = D[stride], D2 = D[2 * stride],
                                   D3 = D[3 * stride];
                        constexprFor<r>(
                            [&](auto b)
                            {
                              local_ke[s][a][b] += phi[b] * D0 + ref[b](0) * D1 + ref[b](1) * D2 +
                                                   ref[b](2) * D3;
                            });
                      });
              });
        }

        // One call site of the accumulation serves every entry of the tile, so that the code of the
        // matrix accumulation is not copied per entry
#pragma unroll 1
        for (unsigned int e = 0; e < max_components * r * r; ++e)
        {
          const auto s = e / (r * r);
          const auto i = i0 + e / r % r;
          const auto j = j0 + e % r;
          if (s >= n_components || i >= n_idofs || j >= n_jdofs || !component_active(s))
            continue;

          Real ke = 0;
          constexprIndex<max_components * r * r>(
              e, [&](auto t) { ke = local_ke[t / (r * r)][t / r % r][t % r]; });
          accumulate(ke, i, j, disp.var(component(s)));
        }
      }

    // The next chunk overwrites the scratch
    if (ch + 1 < n_chunks)
      team.team_barrier();
  }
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
