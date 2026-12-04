//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosNodalKernelBase.h"

namespace Moose::Kokkos
{

/**
 * The base class for a user to derive their own Kokkos nodal kernels.
 *
 * The user should define computeQpResidual(), computeQpJacobian(), and computeQpOffDiagJacobian()
 * as inlined public methods in their derived class (not virtual override). The signature of
 * computeQpResidual() expected to be defined in the derived class is as follows:
 *
 * @tparam Derived The object type
 * @param qp The dummy quadrature point index (= 0)
 * @param datum The AssemblyDatum object of the current thread
 * @returns The residual contribution
 *
 * template <typename Derived>
 * KOKKOS_FUNCTION Real computeQpResidual(const unsigned int qp, AssemblyDatum & datum) const;
 *
 * The signatures of computeQpJacobian() and computeQpOffDiagJacobian() can be found in the code
 * below, and their definition in the derived class is optional. If they are defined in the derived
 * class, they will hide the default definitions in the base class.
 */
class NodalKernel : public NodalKernelBase
{
public:
  static InputParameters validParams();

  /**
   * Constructor
   */
  NodalKernel(const InputParameters & parameters);

  /**
   * Dispatch residual calculation
   */
  virtual void computeResidual() override;
  /**
   * Dispatch diagonal and off-diagonal Jacobian calculation
   */
  virtual void computeJacobian() override;

  /**
   * Default methods to prevent compile errors even when these methods were not defined in the
   * derived class
   */
  ///@{
  /**
   * Compute diagonal Jacobian contribution on a node
   * @tparam Derived The object type
   * @param qp The dummy quadrature point index (= 0)
   * @param datum The AssemblyDatum object of the current thread
   * @returns The diagonal Jacobian contribution
   */
  template <typename Derived>
  KOKKOS_FUNCTION Real computeQpJacobian(const unsigned int /* qp */,
                                         AssemblyDatum & /* datum */) const
  {
    ::Kokkos::abort("Default computeQpJacobian() should never be called. Make sure you properly "
                    "redefined this method in your class without typos.");

    return 0;
  }
  /**
   * Compute off-diagonal Jacobian contribution on a node
   * @tparam Derived The object type
   * @param jvar The variable number for column
   * @param qp The dummy quadrature point index (= 0)
   * @param datum The AssemblyDatum object of the current thread
   * @returns The off-diagonal Jacobian contribution
   */
  template <typename Derived>
  KOKKOS_FUNCTION Real computeQpOffDiagJacobian(const unsigned int /* jvar */,
                                                const unsigned int /* qp */,
                                                AssemblyDatum & /* datum */) const
  {
    ::Kokkos::abort(
        "Default computeQpOffDiagJacobian() should never be called. Make sure you properly "
        "redefined this method in your class without typos.");

    return 0;
  }
  ///@}

  /**
   * Functions used to check if users have overriden the hook methods, whose calculations can be
   * skipped when not overriden
   * @returns The function pointer of the default hook method
   */
  ///@{
  template <typename Derived>
  static auto defaultJacobian()
  {
    return &NodalKernel::computeQpJacobian<Derived>;
  }
  template <typename Derived>
  static auto defaultOffDiagJacobian()
  {
    return &NodalKernel::computeQpOffDiagJacobian<Derived>;
  }
  ///@}

  /**
   * The parallel computation entry functions called by Kokkos
   */
  ///@{
  template <typename Derived, bool displaced>
  KOKKOS_FUNCTION void operator()(DeformationLoop<ResidualLoop, displaced>,
                                  const ThreadID tid,
                                  const Derived & kernel) const;
  template <typename Derived, bool displaced>
  KOKKOS_FUNCTION void operator()(DeformationLoop<JacobianLoop, displaced>,
                                  const ThreadID tid,
                                  const Derived & kernel) const;
  template <typename Derived, bool displaced>
  KOKKOS_FUNCTION void operator()(DeformationLoop<OffDiagJacobianLoop, displaced>,
                                  const ThreadID tid,
                                  const Derived & kernel) const;
  ///@}

protected:
  /**
   * Current solution at nodes
   */
  const VariableValue _u;

private:
  /**
   * Flag whether this kernel is boundary-restricted
   */
  const bool _boundary_restricted;
};

template <typename Derived, bool displaced>
KOKKOS_FUNCTION void
NodalKernel::operator()(DeformationLoop<ResidualLoop, displaced>,
                        const ThreadID tid,
                        const Derived & kernel) const
{
  auto comp = _thread(tid, 0);
  auto node = _boundary_restricted ? kokkosBoundaryNodeID(_thread(tid, 1))
                                   : kokkosBlockNodeID(_thread(tid, 1));
  auto & sys = kokkosSystem(_kokkos_var.sys(comp));

  if (!sys.isNodalDefined(node, _kokkos_var.var(comp)))
    return;

  AssemblyDatum datum(node,
                      kokkosAssembly(),
                      kokkosSystems(),
                      _kokkos_var,
                      _kokkos_var.var(comp),
                      _deformation,
                      std::bool_constant<displaced>{},
                      comp);

  Real local_re = kernel.template computeQpResidual<Derived>(0, datum);

  accumulateTaggedNodalResidual(
      true, local_re * sys.getVariableScalingFactor(_kokkos_var.var(comp)), node, comp);
}

template <typename Derived, bool displaced>
KOKKOS_FUNCTION void
NodalKernel::operator()(DeformationLoop<JacobianLoop, displaced>,
                        const ThreadID tid,
                        const Derived & kernel) const
{
  auto comp = _thread(tid, 0);
  auto node = _boundary_restricted ? kokkosBoundaryNodeID(_thread(tid, 1))
                                   : kokkosBlockNodeID(_thread(tid, 1));
  auto & sys = kokkosSystem(_kokkos_var.sys(comp));

  if (!sys.isNodalDefined(node, _kokkos_var.var(comp)))
    return;

  AssemblyDatum datum(node,
                      kokkosAssembly(),
                      kokkosSystems(),
                      _kokkos_var,
                      _kokkos_var.var(comp),
                      _deformation,
                      std::bool_constant<displaced>{},
                      comp);

  Real local_ke = kernel.template computeQpJacobian<Derived>(0, datum);

  accumulateTaggedNodalMatrix(true,
                              local_ke * sys.getVariableScalingFactor(_kokkos_var.var(comp)),
                              node,
                              _kokkos_var.var(comp),
                              comp);
}

template <typename Derived, bool displaced>
KOKKOS_FUNCTION void
NodalKernel::operator()(DeformationLoop<OffDiagJacobianLoop, displaced>,
                        const ThreadID tid,
                        const Derived & kernel) const
{
  auto comp = _thread(tid, 0);
  auto node = _boundary_restricted ? kokkosBoundaryNodeID(_thread(tid, 2))
                                   : kokkosBlockNodeID(_thread(tid, 2));
  auto & sys = kokkosSystem(_kokkos_var.sys(comp));
  auto jvar = sys.getFieldCoupling(_kokkos_var.var(comp))[_thread(tid, 1)];

  if (!sys.isNodalDefined(node, _kokkos_var.var(comp)))
    return;

  AssemblyDatum datum(node,
                      kokkosAssembly(),
                      kokkosSystems(),
                      _kokkos_var,
                      jvar,
                      _deformation,
                      std::bool_constant<displaced>{},
                      comp);

  Real local_ke = kernel.template computeQpOffDiagJacobian<Derived>(jvar, 0, datum);

  accumulateTaggedNodalMatrix(
      true, local_ke * sys.getVariableScalingFactor(_kokkos_var.var(comp)), node, jvar, comp);
}

} // namespace Moose::Kokkos
