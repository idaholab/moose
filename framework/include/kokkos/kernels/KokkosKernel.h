//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosKernelBase.h"
#include "KokkosPrecomputeHooks.h"

namespace Moose::Kokkos
{

/**
 * The base class for a user to derive their own Kokkos kernels.
 *
 * A Kokkos kernel computes its residual contribution as a sum of terms, each the product of a
 * coefficient computed once per quadrature point and one test function quantity:
 *
 *   R_i = sum_qp JxW (f_value psi_i + f_grad . grad psi_i)
 *
 * The user defines the coefficient hooks as inlined public template methods in their derived class
 * (not virtual overrides). The residual hooks, of which at least one must be defined, are
 *
 * template <typename Derived>
 * KOKKOS_FUNCTION Real precomputeQpResidualValue(const unsigned int qp,
 *                                                AssemblyDatum & datum) const;
 * template <typename Derived>
 * KOKKOS_FUNCTION Real3 precomputeQpResidualGrad(const unsigned int qp,
 *                                                AssemblyDatum & datum) const;
 *
 * The Jacobian hooks follow the same pattern with additional arguments, and each is optional:
 * precomputeQpJacobian{Value,Grad}(j, qp, datum),
 * precomputeQpOffDiagJacobian{Value,Grad}(j, jvar, qp, datum), and
 * precomputeQpOffDiagJacobianScalar{Value,Grad}(j, jvar, qp, datum). Only the terms whose hooks
 * are defined are assembled. KokkosPrecomputeHookTraits.h documents the hook families.
 */
class Kernel : public KernelBase
{
public:
  static InputParameters validParams();

  /// Kernels assemble the products of precompute hooks with the test functions
  static constexpr bool uses_precompute_hooks = true;
  /// Kernels support the precomputeQpOffDiagJacobianScalar{Value,Grad}() hooks
  static constexpr bool supports_scalar_jacobian = true;

  /**
   * Constructor
   */
  Kernel(const InputParameters & parameters);

  /**
   * Dispatch residual calculation
   */
  virtual void computeResidual() override;
  /**
   * Dispatch diagonal and off-diagonal Jacobian calculation
   */
  virtual void computeJacobian() override;

  /**
   * The team operation called by Kokkos for each team of elements
   */
  template <typename Derived, typename Loop>
  KOKKOS_FUNCTION void
  operator()(Loop, const TeamMember<Loop> & team, const Derived & kernel) const;

protected:
  /**
   * Current test function
   */
  const VariableTestValue _test;
  /**
   * Gradient of the current test function
   */
  const VariableTestGradient _grad_test;
  /**
   * Current shape function
   */
  const VariablePhiValue _phi;
  /**
   * Gradient of the current shape function
   */
  const VariablePhiGradient _grad_phi;
  /**
   * Current solution at quadrature points
   */
  const VariableValue _u;
  /**
   * Gradient of the current solution at quadrature points
   */
  const VariableGradient _grad_u;
};

template <typename Derived, typename Loop>
KOKKOS_FUNCTION void
Kernel::operator()(Loop, const TeamMember<Loop> & team, const Derived & kernel) const
{
  precomputeTeamLoop<Loop>(
      kernel,
      team,
      numKokkosBlockElements(),
      [&](const ThreadID e)
      {
        // A reference to libMesh::invalid_uint is not valid in device code
        const unsigned int side = libMesh::invalid_uint;
        return ::Kokkos::pair<ContiguousElementID, unsigned int>(kokkosBlockElementID(e), side);
      });
}

} // namespace Moose::Kokkos
