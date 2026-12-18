//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosHeader.h"

#include <type_traits>
#include <utility>

namespace Moose::Kokkos
{

class AssemblyDatum;

/**
 * Tags of the off-diagonal Jacobian hooks for a coupled variable of the other kind than the
 * variable of the object: VectorTrial for a coupled vector variable of a standard object, and
 * StandardTrial for a coupled standard variable of a vector object. A hook for a coupled variable
 * of the same kind takes no tag.
 */
///@{
struct VectorTrial
{
};
struct StandardTrial
{
};
///@}

/**
 * Shape function quantities that name the hooks
 */
enum class Quantity
{
  Value,
  Grad,
  Curl
};

/**
 * Detection and invocation of the hooks of a residual object. A residual object factors its weak
 * form at each quadrature point. The residual hooks return the coefficient f_t of each test
 * function quantity t, and the Jacobian hooks return the derivative D_ts = d f_t / d s of that
 * coefficient with respect to each trial function quantity s:
 *
 *   R_i = sum_qp JxW sum_t f_t . B_t(psi_i)
 *   K_ij = sum_qp JxW sum_{t,s} B_t(psi_i) . D_ts . B_s(phi_j)
 *
 * where B_t is the value, gradient, or curl. The hooks are
 *
 *   computeQpResidual{Value,Grad,Curl}(qp, datum)
 *   computeQpJacobian{Value,Grad,Curl}{Value,Grad,Curl}(qp, datum)
 *   computeQpOffDiagJacobian{Value,Grad,Curl}{Value,Grad,Curl}(jvar, qp, datum)
 *   computeQpOffDiagJacobian{Value,Grad,Curl}{Value,Grad,Curl}(tag, jvar, qp, datum)
 *   computeQpOffDiagJacobianScalar{Value,Grad,Curl}(j, jvar, qp, datum)
 *
 * The first quantity in a name is the test function quantity t, and the second is the trial
 * function quantity s. The tag is VectorTrial or StandardTrial, for a coupled variable of the
 * other kind. The scalar variable hooks return the derivative with respect to DOF j of the scalar
 * variable. The assembly loops evaluate only the terms whose
 * hooks the object defines, so an object pays nothing for the terms it does not have. Each
 * accessor has a member defined, and a static method call() that forwards the arguments to the
 * hook.
 */
///@{
template <typename Object, Quantity test, typename = void>
struct ResidualHook
{
  static constexpr bool defined = false;
};
template <typename Object, Quantity test, Quantity trial, typename = void>
struct JacobianHook
{
  static constexpr bool defined = false;
};
/// Tag is void for a coupled variable of the same kind as the variable of the object
template <typename Object, Quantity test, Quantity trial, typename Tag, typename = void>
struct OffDiagJacobianHook
{
  static constexpr bool defined = false;
};
template <typename Object, Quantity test, typename = void>
struct OffDiagJacobianScalarHook
{
  static constexpr bool defined = false;
};

#define MOOSE_KOKKOS_HOOK_ACCESSOR(hook, ...)                                                      \
  {                                                                                                \
    static constexpr bool defined = true;                                                          \
    template <typename... Args>                                                                    \
    KOKKOS_FUNCTION static auto call(const Object & object, Args &&... args)                       \
    {                                                                                              \
      return object.template hook<Object>(__VA_ARGS__ std::forward<Args>(args)...);                \
    }                                                                                              \
  }

#define MOOSE_KOKKOS_TRIAL_TAG Tag{},

#define MOOSE_KOKKOS_HOOK_CALL(hook, ...)                                                          \
  std::void_t<decltype(std::declval<const Object &>().template hook<Object>(__VA_ARGS__))>

#define MOOSE_KOKKOS_DATUM std::declval<AssemblyDatum &>()

#define MOOSE_KOKKOS_RESIDUAL_HOOK(test)                                                           \
  template <typename Object>                                                                       \
  struct ResidualHook<Object,                                                                      \
                      Quantity::test,                                                              \
                      MOOSE_KOKKOS_HOOK_CALL(computeQpResidual##test, 0u, MOOSE_KOKKOS_DATUM)>     \
  MOOSE_KOKKOS_HOOK_ACCESSOR(computeQpResidual##test, )

#define MOOSE_KOKKOS_JACOBIAN_HOOK(test, trial)                                                    \
  template <typename Object>                                                                       \
  struct JacobianHook<Object,                                                                      \
                      Quantity::test,                                                              \
                      Quantity::trial,                                                             \
                      MOOSE_KOKKOS_HOOK_CALL(                                                      \
                          computeQpJacobian##test##trial, 0u, MOOSE_KOKKOS_DATUM)>                 \
      MOOSE_KOKKOS_HOOK_ACCESSOR(computeQpJacobian##test##trial, );                                \
  template <typename Object>                                                                       \
  struct OffDiagJacobianHook<                                                                      \
      Object,                                                                                      \
      Quantity::test,                                                                              \
      Quantity::trial,                                                                             \
      void,                                                                                        \
      MOOSE_KOKKOS_HOOK_CALL(computeQpOffDiagJacobian##test##trial, 0u, 0u, MOOSE_KOKKOS_DATUM)>   \
      MOOSE_KOKKOS_HOOK_ACCESSOR(computeQpOffDiagJacobian##test##trial, );                         \
  template <typename Object, typename Tag>                                                         \
  struct OffDiagJacobianHook<                                                                      \
      Object,                                                                                      \
      Quantity::test,                                                                              \
      Quantity::trial,                                                                             \
      Tag,                                                                                         \
      MOOSE_KOKKOS_HOOK_CALL(                                                                      \
          computeQpOffDiagJacobian##test##trial, std::declval<Tag>(), 0u, 0u, MOOSE_KOKKOS_DATUM)> \
  MOOSE_KOKKOS_HOOK_ACCESSOR(computeQpOffDiagJacobian##test##trial, MOOSE_KOKKOS_TRIAL_TAG)

#define MOOSE_KOKKOS_JACOBIAN_HOOK_ROW(test)                                                       \
  MOOSE_KOKKOS_RESIDUAL_HOOK(test);                                                                \
  MOOSE_KOKKOS_JACOBIAN_HOOK(test, Value);                                                         \
  MOOSE_KOKKOS_JACOBIAN_HOOK(test, Grad);                                                          \
  MOOSE_KOKKOS_JACOBIAN_HOOK(test, Curl);                                                          \
  template <typename Object>                                                                       \
  struct OffDiagJacobianScalarHook<                                                                \
      Object,                                                                                      \
      Quantity::test,                                                                              \
      MOOSE_KOKKOS_HOOK_CALL(                                                                      \
          computeQpOffDiagJacobianScalar##test, 0u, 0u, 0u, MOOSE_KOKKOS_DATUM)>                   \
  MOOSE_KOKKOS_HOOK_ACCESSOR(computeQpOffDiagJacobianScalar##test, )

MOOSE_KOKKOS_JACOBIAN_HOOK_ROW(Value);
MOOSE_KOKKOS_JACOBIAN_HOOK_ROW(Grad);
MOOSE_KOKKOS_JACOBIAN_HOOK_ROW(Curl);

#undef MOOSE_KOKKOS_JACOBIAN_HOOK_ROW
#undef MOOSE_KOKKOS_JACOBIAN_HOOK
#undef MOOSE_KOKKOS_RESIDUAL_HOOK
#undef MOOSE_KOKKOS_TRIAL_TAG
#undef MOOSE_KOKKOS_HOOK_ACCESSOR
///@}

/**
 * Whether an object defines a Jacobian hook of test function quantity test
 */
///@{
template <typename Object, Quantity test>
inline constexpr bool has_jacobian_row = JacobianHook<Object, test, Quantity::Value>::defined ||
                                         JacobianHook<Object, test, Quantity::Grad>::defined ||
                                         JacobianHook<Object, test, Quantity::Curl>::defined;
template <typename Object, Quantity test, typename Tag>
inline constexpr bool has_offdiag_jacobian_row =
    OffDiagJacobianHook<Object, test, Quantity::Value, Tag>::defined ||
    OffDiagJacobianHook<Object, test, Quantity::Grad, Tag>::defined ||
    OffDiagJacobianHook<Object, test, Quantity::Curl, Tag>::defined;
///@}

/**
 * Whether an object defines any hook of a family
 */
///@{
template <typename Object>
inline constexpr bool has_residual_hook =
    ResidualHook<Object, Quantity::Value>::defined ||
    ResidualHook<Object, Quantity::Grad>::defined || ResidualHook<Object, Quantity::Curl>::defined;
template <typename Object>
inline constexpr bool has_jacobian_hook =
    has_jacobian_row<Object, Quantity::Value> || has_jacobian_row<Object, Quantity::Grad> ||
    has_jacobian_row<Object, Quantity::Curl>;
template <typename Object, typename Tag>
inline constexpr bool has_offdiag_jacobian_trial_hook =
    has_offdiag_jacobian_row<Object, Quantity::Value, Tag> ||
    has_offdiag_jacobian_row<Object, Quantity::Grad, Tag> ||
    has_offdiag_jacobian_row<Object, Quantity::Curl, Tag>;
template <typename Object>
inline constexpr bool has_offdiag_jacobian_hook =
    has_offdiag_jacobian_trial_hook<Object, void> ||
    has_offdiag_jacobian_trial_hook<Object, VectorTrial> ||
    has_offdiag_jacobian_trial_hook<Object, StandardTrial>;
template <typename Object>
inline constexpr bool has_offdiag_jacobian_scalar_hook =
    OffDiagJacobianScalarHook<Object, Quantity::Value>::defined ||
    OffDiagJacobianScalarHook<Object, Quantity::Grad>::defined ||
    OffDiagJacobianScalarHook<Object, Quantity::Curl>::defined;
///@}

/**
 * Detection of the hooks of earlier Kokkos residual objects. The assembly ignores them, so the
 * dispatcher rejects an object that defines one. A partially converted object then fails to
 * compile instead of assembling a wrong Jacobian.
 */
///@{
#define MOOSE_KOKKOS_LEGACY_HOOK(hook, ...)                                                        \
  template <typename Object, typename = void>                                                      \
  struct HasLegacy_##hook : std::false_type                                                        \
  {                                                                                                \
  };                                                                                               \
  template <typename Object>                                                                       \
  struct HasLegacy_##hook<Object, MOOSE_KOKKOS_HOOK_CALL(hook, __VA_ARGS__)> : std::true_type      \
  {                                                                                                \
  }

MOOSE_KOKKOS_LEGACY_HOOK(precomputeQpResidual, 0u, MOOSE_KOKKOS_DATUM);
MOOSE_KOKKOS_LEGACY_HOOK(precomputeQpJacobian, 0u, 0u, MOOSE_KOKKOS_DATUM);
MOOSE_KOKKOS_LEGACY_HOOK(precomputeQpOffDiagJacobian, 0u, 0u, 0u, MOOSE_KOKKOS_DATUM);
MOOSE_KOKKOS_LEGACY_HOOK(computeQpResidual, 0u, 0u, MOOSE_KOKKOS_DATUM);
MOOSE_KOKKOS_LEGACY_HOOK(computeQpJacobian, 0u, 0u, 0u, MOOSE_KOKKOS_DATUM);
MOOSE_KOKKOS_LEGACY_HOOK(computeQpOffDiagJacobian, 0u, 0u, 0u, 0u, MOOSE_KOKKOS_DATUM);
MOOSE_KOKKOS_LEGACY_HOOK(computeQpOffDiagJacobianScalar, 0u, 0u, 0u, 0u, MOOSE_KOKKOS_DATUM);

#undef MOOSE_KOKKOS_LEGACY_HOOK

template <typename Object>
inline constexpr bool has_legacy_hook =
    HasLegacy_precomputeQpResidual<Object>::value ||
    HasLegacy_precomputeQpJacobian<Object>::value ||
    HasLegacy_precomputeQpOffDiagJacobian<Object>::value ||
    HasLegacy_computeQpResidual<Object>::value || HasLegacy_computeQpJacobian<Object>::value ||
    HasLegacy_computeQpOffDiagJacobian<Object>::value ||
    HasLegacy_computeQpOffDiagJacobianScalar<Object>::value;
///@}

#undef MOOSE_KOKKOS_DATUM
#undef MOOSE_KOKKOS_HOOK_CALL

} // namespace Moose::Kokkos
