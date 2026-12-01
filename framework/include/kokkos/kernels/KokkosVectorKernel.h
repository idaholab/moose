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
 * The base class for a user to derive their own Kokkos vector kernels on vector variables.
 *
 * A Kokkos vector kernel computes its residual contribution as a sum of terms, each the product of
 * a coefficient computed once per quadrature point and one test function quantity:
 *
 *   R_i = sum_qp JxW (f_value . psi_i + f_grad : grad psi_i + f_curl . curl psi_i)
 *
 * The coefficient hooks are precomputeQpResidual{Value,Grad,Curl}(qp, datum), returning Real3,
 * Real33, and Real3, respectively, of which at least one must be defined, and the optional
 * Jacobian hooks precomputeQpJacobian{Value,Grad,Curl}(j, qp, datum) and
 * precomputeQpOffDiagJacobian{Value,Grad,Curl}(j, jvar, qp, datum). Only the terms whose hooks
 * are defined are assembled. KokkosPrecomputeHookTraits.h documents the hook families.
 */
class VectorKernel : public KernelBase
{
public:
  static InputParameters validParams();

  /// Vector kernels assemble the products of precompute hooks with the test functions
  static constexpr bool uses_precompute_hooks = true;
  /// Vector objects assemble vector test functions
  static constexpr bool uses_vector_test_functions = true;

  /**
   * Constructor
   */
  VectorKernel(const InputParameters & parameters);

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
   * Current vector test function
   */
  const VectorVariableTestValue _test;
  /**
   * Gradient of the current vector test function
   */
  const VectorVariableTestGradient _grad_test;
  /**
   * Current vector shape function
   */
  const VectorVariablePhiValue _phi;
  /**
   * Gradient of the current vector shape function
   */
  const VectorVariablePhiGradient _grad_phi;
  /**
   * Current vector solution at quadrature points
   */
  const VectorVariableValue _u;
  /**
   * Gradient of the current vector solution at quadrature points
   */
  const VectorVariableGradient _grad_u;
  /**
   * Curl of the current vector test function
   */
  const VectorVariableTestCurl _curl_test;
  /**
   * Curl of the current vector shape function
   */
  const VectorVariablePhiCurl _curl_phi;
  /**
   * Curl of the current vector solution at quadrature points
   */
  const VectorVariableCurl _curl_u;
};

template <typename Derived, typename Loop>
KOKKOS_FUNCTION void
VectorKernel::operator()(Loop, const TeamMember<Loop> & team, const Derived & kernel) const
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
