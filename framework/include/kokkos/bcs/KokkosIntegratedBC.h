//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosIntegratedBCBase.h"
#include "KokkosPrecomputeHooks.h"

namespace Moose::Kokkos
{

/**
 * The base class for a user to derive their own Kokkos integrated boundary conditions.
 *
 * A Kokkos integrated BC computes its residual contribution on a boundary side as a sum of terms,
 * each the product of a coefficient computed once per quadrature point and one test function
 * quantity:
 *
 *   R_i = sum_qp JxW (f_value psi_i + f_grad . grad psi_i)
 *
 * The coefficient hooks are precomputeQpResidual{Value,Grad}(qp, datum), returning Real and Real3,
 * respectively, of which at least one must be defined, and the optional Jacobian hooks
 * precomputeQpJacobian{Value,Grad}(j, qp, datum),
 * precomputeQpOffDiagJacobian{Value,Grad}(j, jvar, qp, datum), and
 * precomputeQpOffDiagJacobianScalar{Value,Grad}(j, jvar, qp, datum). Only the terms whose hooks
 * are defined are assembled. KokkosPrecomputeHookTraits.h documents the hook families.
 */
class IntegratedBC : public IntegratedBCBase
{
public:
  static InputParameters validParams();

  /// Integrated BCs assemble the products of precompute hooks with the test functions
  static constexpr bool uses_precompute_hooks = true;
  /// Integrated BCs support the precomputeQpOffDiagJacobianScalar{Value,Grad}() hooks
  static constexpr bool supports_scalar_jacobian = true;

  /**
   * Constructor
   */
  IntegratedBC(const InputParameters & parameters);

  /**
   * Dispatch residual calculation
   */
  virtual void computeResidual() override;
  /**
   * Dispatch diagonal and off-diagonal Jacobian calculation
   */
  virtual void computeJacobian() override;

  /**
   * The team operation called by Kokkos for each team of sides
   */
  template <typename Derived, typename Loop>
  KOKKOS_FUNCTION void
  operator()(Loop, const TeamMember<Loop> & team, const Derived & bc) const;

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
IntegratedBC::operator()(Loop, const TeamMember<Loop> & team, const Derived & bc) const
{
  precomputeTeamLoop<Loop>(
      bc,
      team,
      numKokkosBoundarySides(),
      [&](const ThreadID e) { return kokkosBoundaryElementSideID(e); });
}

} // namespace Moose::Kokkos
