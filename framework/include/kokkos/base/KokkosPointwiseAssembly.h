//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosPointwiseHookTraits.h"
#include "KokkosVariableValue.h"

namespace Moose::Kokkos
{

/**
 * The per-quadrature-point coefficients of the pointwise hooks of one assembled quantity,
 * transformed for contraction with the test functions
 */
template <typename Coefficient, typename GradCoefficient>
struct PointwiseTerms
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
 * Test function quantities of the field types assembled by pointwise residual objects
 */
///@{
template <bool is_vector>
struct PointwiseField;

template <>
struct PointwiseField<false>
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
struct PointwiseField<true>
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
pointwiseTerms(AssemblyDatum & datum,
               const unsigned int qp,
               [[maybe_unused]] Value value,
               [[maybe_unused]] Grad grad,
               [[maybe_unused]] Curl curl)
{
  using Field = PointwiseField<is_vector>;

  PointwiseTerms<typename Field::Coefficient, typename Field::GradCoefficient> terms{};

  [[maybe_unused]] const auto JxW = datum.JxW(qp);

  if constexpr (has_value)
    terms.value = JxW * value();
  if constexpr (has_grad)
    terms.grad = Field::pullBack(JxW * grad(), datum, qp);
  if constexpr (has_curl)
    terms.curl = JxW * curl();

  return terms;
}

/**
 * Contract pointwise coefficients with the test functions of one test function DOF
 */
template <bool is_vector, bool has_value, bool has_grad, bool has_curl, typename Terms>
KOKKOS_FUNCTION Real
contractTerms(const Terms & terms,
              AssemblyDatum & datum,
              [[maybe_unused]] const unsigned int i,
              [[maybe_unused]] const unsigned int qp)
{
  using Field = PointwiseField<is_vector>;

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
 * Apply a Jacobian block D to a trial function quantity x, contracting the trailing indices of D
 * with all indices of x. A block of type Real whose test and trial quantities have the same type
 * is a multiple of the identity.
 * @tparam Out The type of the test function coefficient
 */
template <typename Out, typename Block, typename In>
KOKKOS_FUNCTION Out
applyBlock(const Block & D, const In & x)
{
  if constexpr (std::is_same_v<Block, Real>)
  {
    static_assert(std::is_same_v<Out, In>,
                  "A Jacobian block of type Real is a multiple of the identity and requires test "
                  "and trial quantities of the same type.");
    return D * x;
  }
  else if constexpr (std::is_same_v<Block, Real3> && std::is_same_v<In, Real>)
  {
    static_assert(std::is_same_v<Out, Real3>, "Wrong Jacobian block type.");
    return D * x;
  }
  else if constexpr (std::is_same_v<Block, Real3> && std::is_same_v<In, Real3>)
  {
    static_assert(std::is_same_v<Out, Real>, "Wrong Jacobian block type.");
    return D * x;
  }
  else if constexpr (std::is_same_v<Block, Real33> && std::is_same_v<In, Real>)
  {
    static_assert(std::is_same_v<Out, Real33>, "Wrong Jacobian block type.");
    return D * x;
  }
  else if constexpr (std::is_same_v<Block, Real33> && std::is_same_v<In, Real3>)
  {
    static_assert(std::is_same_v<Out, Real3>, "Wrong Jacobian block type.");
    return D * x;
  }
  else if constexpr (std::is_same_v<Block, Real33> && std::is_same_v<In, Real33>)
  {
    static_assert(std::is_same_v<Out, Real>, "Wrong Jacobian block type.");
    return D.contract(x);
  }
  else if constexpr (std::is_same_v<Block, Real333> && std::is_same_v<In, Real3>)
  {
    static_assert(std::is_same_v<Out, Real33>, "Wrong Jacobian block type.");
    Real33 y;
    for (unsigned int a = 0; a < Moose::dim; ++a)
      for (unsigned int b = 0; b < Moose::dim; ++b)
        for (unsigned int c = 0; c < Moose::dim; ++c)
          y(a, b) += D(a, b, c) * x(c);
    return y;
  }
  else if constexpr (std::is_same_v<Block, Real333> && std::is_same_v<In, Real33>)
  {
    static_assert(std::is_same_v<Out, Real3>, "Wrong Jacobian block type.");
    Real3 y;
    for (unsigned int a = 0; a < Moose::dim; ++a)
      for (unsigned int b = 0; b < Moose::dim; ++b)
        for (unsigned int c = 0; c < Moose::dim; ++c)
          y(a) += D(a, b, c) * x(b, c);
    return y;
  }
  else if constexpr (std::is_same_v<Block, Real3333> && std::is_same_v<In, Real33>)
  {
    static_assert(std::is_same_v<Out, Real33>, "Wrong Jacobian block type.");
    Real33 y;
    for (unsigned int a = 0; a < Moose::dim; ++a)
      for (unsigned int b = 0; b < Moose::dim; ++b)
        for (unsigned int c = 0; c < Moose::dim; ++c)
          for (unsigned int d = 0; d < Moose::dim; ++d)
            y(a, b) += D(a, b, c, d) * x(c, d);
    return y;
  }
  else
    static_assert(libMesh::always_false<Block>,
                  "A Jacobian block must be Real, Real3, Real33, Real333, or Real3333, of the rank "
                  "that maps the trial function quantity to the test function coefficient.");
}

/**
 * The trial function quantities of one trial function DOF at a quadrature point, in physical
 * space. Only the quantities that the Jacobian hooks use are evaluated.
 */
///@{
template <bool vector_trial>
struct TrialQuantities;

template <>
struct TrialQuantities<false>
{
  Real value;
  Real3 grad;
};

template <>
struct TrialQuantities<true>
{
  Real3 value;
  Real33 grad;
  Real3 curl;
};

template <bool vector_trial, bool value, bool grad, bool curl>
KOKKOS_FUNCTION TrialQuantities<vector_trial>
trialQuantities(AssemblyDatum & datum,
                [[maybe_unused]] const unsigned int j,
                [[maybe_unused]] const unsigned int qp)
{
  TrialQuantities<vector_trial> trial{};

  if constexpr (!vector_trial)
  {
    static_assert(!curl, "A standard variable has no curl.");

    if constexpr (value)
      trial.value = VariablePhiValue()(datum, j, qp);
    if constexpr (grad)
      trial.grad = VariablePhiGradient()(datum, j, qp);
  }
  else
  {
    if constexpr (value)
      trial.value = VectorVariablePhiValue()(datum, j, qp);
    if constexpr (grad)
      trial.grad = VectorVariablePhiGradient()(datum, j, qp);
    if constexpr (curl)
      trial.curl = VectorVariablePhiCurl()(datum, j, qp);
  }

  return trial;
}
///@}

/**
 * The Jacobian blocks of one test function quantity, indexed by the trial function quantity
 */
///@{
template <typename Object, Quantity test>
struct JacobianRow
{
  template <Quantity trial>
  using Block = JacobianHook<Object, test, trial>;
};

template <typename Object, Quantity test, typename Tag>
struct OffDiagJacobianRow
{
  template <Quantity trial>
  using Block = OffDiagJacobianHook<Object, test, trial, Tag>;
};

/// The tag of the off-diagonal Jacobian hooks of an object for a coupled variable
template <bool is_vector, bool vector_trial>
using TrialTag = std::conditional_t<is_vector == vector_trial,
                                    void,
                                    std::conditional_t<vector_trial, VectorTrial, StandardTrial>>;

/// Whether any Jacobian block of the rows Rows uses trial function quantity trial
template <template <Quantity> class Rows, Quantity trial>
inline constexpr bool trial_used = Rows<Quantity::Value>::template Block<trial>::defined ||
                                   Rows<Quantity::Grad>::template Block<trial>::defined ||
                                   Rows<Quantity::Curl>::template Block<trial>::defined;

/// Whether any Jacobian block of the row Row is defined
template <typename Row>
inline constexpr bool row_defined =
    Row::template Block<Quantity::Value>::defined || Row::template Block<Quantity::Grad>::defined ||
    Row::template Block<Quantity::Curl>::defined;
///@}

/**
 * Get the coefficient of one test function quantity for one trial function DOF by applying the
 * Jacobian blocks of the quantity to the trial function quantities
 * @tparam Out The type of the coefficient
 * @tparam Row The Jacobian blocks of the test function quantity
 * @param args The arguments of the hooks
 */
template <typename Out, typename Row, typename Object, typename Trial, typename... Args>
KOKKOS_FUNCTION Out
rowCoefficient(const Object & object, const Trial & trial, Args &&... args)
{
  using ValueBlock = typename Row::template Block<Quantity::Value>;
  using GradBlock = typename Row::template Block<Quantity::Grad>;
  using CurlBlock = typename Row::template Block<Quantity::Curl>;

  Out coef{};

  if constexpr (ValueBlock::defined)
    coef += applyBlock<Out>(ValueBlock::call(object, args...), trial.value);
  if constexpr (GradBlock::defined)
    coef += applyBlock<Out>(GradBlock::call(object, args...), trial.grad);
  if constexpr (CurlBlock::defined)
    coef += applyBlock<Out>(CurlBlock::call(object, args...), trial.curl);

  return coef;
}

/**
 * Get the pointwise terms of one trial function DOF at a quadrature point from the Jacobian
 * blocks
 * @tparam Rows The Jacobian rows, as a template of the test function quantity
 * @param args The arguments of the hooks
 */
template <bool is_vector,
          bool vector_trial,
          template <Quantity> class Rows,
          typename Object,
          typename... Args>
KOKKOS_FUNCTION auto
jacobianTerms(const Object & object,
              AssemblyDatum & datum,
              const unsigned int j,
              const unsigned int qp,
              Args &&... args)
{
  using Field = PointwiseField<is_vector>;
  using ValueRow = Rows<Quantity::Value>;
  using GradRow = Rows<Quantity::Grad>;
  using CurlRow = Rows<Quantity::Curl>;

  static_assert(is_vector || !row_defined<CurlRow>, "Only vector objects have a curl term.");

  const auto trial = trialQuantities<vector_trial,
                                     trial_used<Rows, Quantity::Value>,
                                     trial_used<Rows, Quantity::Grad>,
                                     trial_used<Rows, Quantity::Curl>>(datum, j, qp);

  return pointwiseTerms<is_vector,
                        row_defined<ValueRow>,
                        row_defined<GradRow>,
                        row_defined<CurlRow>>(
      datum,
      qp,
      [&]()
      {
        return rowCoefficient<typename Field::Coefficient, ValueRow>(
            object, trial, args..., qp, datum);
      },
      [&]()
      {
        return rowCoefficient<typename Field::GradCoefficient, GradRow>(
            object, trial, args..., qp, datum);
      },
      [&]()
      {
        return rowCoefficient<typename Field::Coefficient, CurlRow>(
            object, trial, args..., qp, datum);
      });
}

/**
 * Hook invocations of each assembled quantity, gathered into pointwise terms
 */
///@{
template <bool is_vector, typename Object>
KOKKOS_FUNCTION auto
pointwiseResidualTerms(const Object & object, AssemblyDatum & datum, const unsigned int qp)
{
  using Value = ResidualHook<Object, Quantity::Value>;
  using Grad = ResidualHook<Object, Quantity::Grad>;
  using Curl = ResidualHook<Object, Quantity::Curl>;

  static_assert(is_vector || !Curl::defined, "Only vector objects have a curl term.");

  return pointwiseTerms<is_vector, Value::defined, Grad::defined, Curl::defined>(
      datum,
      qp,
      [&]()
      {
        if constexpr (Value::defined)
          return Value::call(object, qp, datum);
      },
      [&]()
      {
        if constexpr (Grad::defined)
          return Grad::call(object, qp, datum);
      },
      [&]()
      {
        if constexpr (Curl::defined)
          return Curl::call(object, qp, datum);
      });
}

template <typename Object>
struct JacobianRows
{
  template <Quantity test>
  using Row = JacobianRow<Object, test>;
};

template <typename Object, typename Tag>
struct OffDiagJacobianRows
{
  template <Quantity test>
  using Row = OffDiagJacobianRow<Object, test, Tag>;
};

template <bool is_vector, typename Object>
KOKKOS_FUNCTION auto
pointwiseJacobianTerms(const Object & object,
                       AssemblyDatum & datum,
                       const unsigned int j,
                       const unsigned int qp)
{
  return jacobianTerms<is_vector, is_vector, JacobianRows<Object>::template Row>(
      object, datum, j, qp);
}

template <bool is_vector, bool vector_trial, typename Object>
KOKKOS_FUNCTION auto
pointwiseOffDiagJacobianTerms(const Object & object,
                              AssemblyDatum & datum,
                              const unsigned int j,
                              const unsigned int qp)
{
  const unsigned int jvar = datum.jvar();

  return jacobianTerms<
      is_vector,
      vector_trial,
      OffDiagJacobianRows<Object, TrialTag<is_vector, vector_trial>>::template Row>(
      object, datum, j, qp, jvar);
}

template <bool is_vector, typename Object>
KOKKOS_FUNCTION auto
pointwiseOffDiagJacobianScalarTerms(const Object & object,
                                    AssemblyDatum & datum,
                                    const unsigned int j,
                                    const unsigned int qp)
{
  using Value = OffDiagJacobianScalarHook<Object, Quantity::Value>;
  using Grad = OffDiagJacobianScalarHook<Object, Quantity::Grad>;
  using Curl = OffDiagJacobianScalarHook<Object, Quantity::Curl>;

  static_assert(is_vector || !Curl::defined, "Only vector objects have a curl term.");

  const unsigned int jvar = datum.jvar();

  return pointwiseTerms<is_vector, Value::defined, Grad::defined, Curl::defined>(
      datum,
      qp,
      [&]()
      {
        if constexpr (Value::defined)
          return Value::call(object, j, jvar, qp, datum);
      },
      [&]()
      {
        if constexpr (Grad::defined)
          return Grad::call(object, j, jvar, qp, datum);
      },
      [&]()
      {
        if constexpr (Curl::defined)
          return Curl::call(object, j, jvar, qp, datum);
      });
}
///@}

/**
 * Assembly loop bodies of pointwise residual objects, passed to
 * ResidualObject::computeResidualInternal() and ResidualObject::computeJacobianInternal()
 */
///@{
/**
 * Get a loop body that contracts pointwise terms with the test functions at every quadrature
 * point
 * @param terms The callable that returns the pointwise terms at a quadrature point. It takes the
 * trial function DOF index j, if any, followed by the quadrature point index.
 * @returns The loop body. It adds the contraction for test function DOFs [i_begin, i_end) to
 * local. Its trailing arguments j are empty for a residual and hold the trial function DOF index
 * for a Jacobian.
 */
template <bool is_vector, bool has_value, bool has_grad, bool has_curl, typename Terms>
KOKKOS_FUNCTION auto
contractBody(AssemblyDatum & datum, Terms terms)
{
  return
      [&datum, terms](Real * local, const unsigned int i_begin, const unsigned int i_end, auto... j)
  {
    for (unsigned int qp = 0; qp < datum.n_qps(); ++qp)
    {
      const auto qp_terms = terms(j..., qp);

      for (unsigned int i = i_begin; i < i_end; ++i)
        local[i] += contractTerms<is_vector, has_value, has_grad, has_curl>(qp_terms, datum, i, qp);
    }
  };
}

template <bool is_vector, typename Object>
KOKKOS_FUNCTION auto
pointwiseResidualBody(const Object & object, AssemblyDatum & datum)
{
  return contractBody<is_vector,
                      ResidualHook<Object, Quantity::Value>::defined,
                      ResidualHook<Object, Quantity::Grad>::defined,
                      ResidualHook<Object, Quantity::Curl>::defined>(
      datum,
      [&object, &datum](const unsigned int qp)
      { return pointwiseResidualTerms<is_vector>(object, datum, qp); });
}

template <bool is_vector, typename Object>
KOKKOS_FUNCTION auto
pointwiseJacobianBody(const Object & object, AssemblyDatum & datum)
{
  return contractBody<is_vector,
                      has_jacobian_row<Object, Quantity::Value>,
                      has_jacobian_row<Object, Quantity::Grad>,
                      has_jacobian_row<Object, Quantity::Curl>>(
      datum,
      [&object, &datum](const unsigned int j, const unsigned int qp)
      { return pointwiseJacobianTerms<is_vector>(object, datum, j, qp); });
}

/**
 * The off-diagonal Jacobian body selects the hooks by the kind of the coupled variable, which is
 * uniform across the block of a coupled variable
 */
template <bool is_vector, typename Object>
KOKKOS_FUNCTION auto
pointwiseOffDiagJacobianBody(const Object & object, AssemblyDatum & datum)
{
  return [&object, &datum](Real * local_ke,
                           const unsigned int i_begin,
                           const unsigned int i_end,
                           const unsigned int j)
  {
    auto body = [&](auto jvar_is_vector_constant)
    {
      constexpr bool jvar_is_vector_type = decltype(jvar_is_vector_constant)::value;
      using Tag = TrialTag<is_vector, jvar_is_vector_type>;

      if constexpr (has_offdiag_jacobian_trial_hook<Object, Tag>)
        contractBody<is_vector,
                     has_offdiag_jacobian_row<Object, Quantity::Value, Tag>,
                     has_offdiag_jacobian_row<Object, Quantity::Grad, Tag>,
                     has_offdiag_jacobian_row<Object, Quantity::Curl, Tag>>(
            datum,
            [&object, &datum](const unsigned int dof, const unsigned int qp)
            {
              return pointwiseOffDiagJacobianTerms<is_vector, jvar_is_vector_type>(
                  object, datum, dof, qp);
            })(local_ke, i_begin, i_end, j);
    };

    if (datum.assembly().isVectorFEType(datum.jfe()))
      body(std::true_type{});
    else
      body(std::false_type{});
  };
}

template <bool is_vector, typename Object>
KOKKOS_FUNCTION auto
pointwiseOffDiagJacobianScalarBody(const Object & object, AssemblyDatum & datum)
{
  return contractBody<is_vector,
                      OffDiagJacobianScalarHook<Object, Quantity::Value>::defined,
                      OffDiagJacobianScalarHook<Object, Quantity::Grad>::defined,
                      OffDiagJacobianScalarHook<Object, Quantity::Curl>::defined>(
      datum,
      [&object, &datum](const unsigned int j, const unsigned int qp)
      { return pointwiseOffDiagJacobianScalarTerms<is_vector>(object, datum, j, qp); });
}
///@}

} // namespace Moose::Kokkos
