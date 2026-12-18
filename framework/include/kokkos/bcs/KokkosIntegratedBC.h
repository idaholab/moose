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
#include "KokkosPointwiseAssembly.h"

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
 * The residual hooks are computeQpResidual{Value,Grad}(qp, datum), returning Real and Real3,
 * respectively, of which at least one must be defined. The optional Jacobian hooks are
 * computeQpJacobian{Value,Grad}{Value,Grad}(qp, datum),
 * computeQpOffDiagJacobian{Value,Grad}{Value,Grad}(jvar, qp, datum), and
 * computeQpOffDiagJacobianScalar{Value,Grad}(j, jvar, qp, datum).
 * Each Jacobian hook returns the derivative of a residual coefficient. The first quantity in its
 * name is the test function quantity, and the second is the trial function quantity.
 * Only the terms whose hooks are defined are assembled. KokkosPointwiseHookTraits.h documents the
 * hook families.
 */
class IntegratedBC : public IntegratedBCBase
{
public:
  static InputParameters validParams();

  /// Integrated BCs assemble the products of pointwise hooks with the test functions
  static constexpr bool uses_pointwise_hooks = true;
  /// Integrated BCs support the computeQpOffDiagJacobianScalar{Value,Grad}() hooks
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
   * The parallel computation entry functions called by Kokkos
   */
  ///@{
  template <typename Derived>
  KOKKOS_FUNCTION void operator()(ResidualLoop, const ThreadID tid, const Derived & bc) const;
  template <typename Derived>
  KOKKOS_FUNCTION void operator()(JacobianLoop, const ThreadID tid, const Derived & bc) const;
  template <typename Derived>
  KOKKOS_FUNCTION void
  operator()(OffDiagJacobianLoop, const ThreadID tid, const Derived & bc) const;
  template <typename Derived>
  KOKKOS_FUNCTION void
  operator()(OffDiagJacobianScalarLoop, const ThreadID tid, const Derived & bc) const;
  ///@}

  /**
   * The parallel computation bodies, which a derived class may hide by defining methods with the
   * same signature as inlined public methods
   */
  ///@{
  /**
   * Compute residual
   * @param bc The boundary condition object of the final derived type
   * @param datum The AssemblyDatum object of the current thread
   */
  template <typename Derived>
  KOKKOS_FUNCTION void computeResidualInternal(const Derived & bc, AssemblyDatum & datum) const;
  /**
   * Compute diagonal Jacobian
   * @param bc The boundary condition object of the final derived type
   * @param datum The AssemblyDatum object of the current thread
   */
  template <typename Derived>
  KOKKOS_FUNCTION void computeJacobianInternal(const Derived & bc, AssemblyDatum & datum) const;
  /**
   * Compute off-diagonal Jacobian
   * @param bc The boundary condition object of the final derived type
   * @param datum The AssemblyDatum object of the current thread
   */
  template <typename Derived>
  KOKKOS_FUNCTION void computeOffDiagJacobianInternal(const Derived & bc,
                                                      AssemblyDatum & datum) const;
  /**
   * Compute scalar off-diagonal Jacobian
   * @param bc The integrated BC object of the final derived type
   * @param datum The AssemblyDatum object of the current thread
   */
  template <typename Derived>
  KOKKOS_FUNCTION void computeOffDiagJacobianScalarInternal(const Derived & bc,
                                                            AssemblyDatum & datum) const;
  ///@}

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

template <typename Derived>
KOKKOS_FUNCTION void
IntegratedBC::operator()(ResidualLoop, const ThreadID tid, const Derived & bc) const
{
  auto comp = _thread(tid, 1);
  auto [elem, side] = kokkosBoundaryElementSideID(_thread(tid, 2));

  AssemblyDatum datum(
      elem, side, kokkosAssembly(), kokkosSystems(), _kokkos_var, _kokkos_var.var(comp), comp);

  datum.set_local_parallel(_thread(tid, 0), _thread.size(0));

  bc.computeResidualInternal(bc, datum);
}

template <typename Derived>
KOKKOS_FUNCTION void
IntegratedBC::operator()(JacobianLoop, const ThreadID tid, const Derived & bc) const
{
  auto comp = _thread(tid, 1);
  auto [elem, side] = kokkosBoundaryElementSideID(_thread(tid, 2));

  AssemblyDatum datum(
      elem, side, kokkosAssembly(), kokkosSystems(), _kokkos_var, _kokkos_var.var(comp), comp);

  datum.set_local_parallel(_thread(tid, 0), _thread.size(0));

  bc.computeJacobianInternal(bc, datum);
}

template <typename Derived>
KOKKOS_FUNCTION void
IntegratedBC::operator()(OffDiagJacobianLoop, const ThreadID tid, const Derived & bc) const
{
  auto comp = _thread(tid, 1);
  auto [elem, side] = kokkosBoundaryElementSideID(_thread(tid, 3));

  auto & sys = kokkosSystem(_kokkos_var.sys(comp));
  auto jvar = sys.getFieldCoupling(_kokkos_var.var(comp))[_thread(tid, 2)];

  if (!sys.isVariableActive(jvar, kokkosMesh().getElementInfo(elem).subdomain))
    return;

  AssemblyDatum datum(elem, side, kokkosAssembly(), kokkosSystems(), _kokkos_var, jvar, comp);

  datum.set_local_parallel(_thread(tid, 0), _thread.size(0));

  bc.computeOffDiagJacobianInternal(bc, datum);
}

template <typename Derived>
KOKKOS_FUNCTION void
IntegratedBC::operator()(OffDiagJacobianScalarLoop, const ThreadID tid, const Derived & bc) const
{
  auto comp = _thread(tid, 0);
  auto [elem, side] = kokkosBoundaryElementSideID(_thread(tid, 2));

  auto & sys = kokkosSystem(_kokkos_var.sys(comp));
  auto jvar = sys.getScalarCoupling(_kokkos_var.var(comp))[_thread(tid, 1)];

  if (!sys.isVariableActive(jvar, kokkosMesh().getElementInfo(elem).subdomain))
    return;

  AssemblyDatum datum(elem, side, kokkosAssembly(), kokkosSystems(), _kokkos_var, jvar, comp);

  bc.computeOffDiagJacobianScalarInternal(bc, datum);
}

template <typename Derived>
KOKKOS_FUNCTION void
IntegratedBC::computeResidualInternal(const Derived & bc, AssemblyDatum & datum) const
{
  ResidualObject::computeResidualInternal(datum,
                                          pointwiseResidualBody</*is_vector=*/false>(bc, datum));
}

template <typename Derived>
KOKKOS_FUNCTION void
IntegratedBC::computeJacobianInternal(const Derived & bc, AssemblyDatum & datum) const
{
  ResidualObject::computeJacobianInternal(datum,
                                          pointwiseJacobianBody</*is_vector=*/false>(bc, datum));
}

template <typename Derived>
KOKKOS_FUNCTION void
IntegratedBC::computeOffDiagJacobianInternal(const Derived & bc, AssemblyDatum & datum) const
{
  ResidualObject::computeJacobianInternal(
      datum, pointwiseOffDiagJacobianBody</*is_vector=*/false>(bc, datum));
}

template <typename Derived>
KOKKOS_FUNCTION void
IntegratedBC::computeOffDiagJacobianScalarInternal(const Derived & bc, AssemblyDatum & datum) const
{
  ResidualObject::computeJacobianInternal(
      datum, pointwiseOffDiagJacobianScalarBody</*is_vector=*/false>(bc, datum));
}

} // namespace Moose::Kokkos
