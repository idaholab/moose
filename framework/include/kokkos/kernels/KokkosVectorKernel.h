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
   * The team operations called by Kokkos for each team of elements
   */
  ///@{
  template <typename Derived, typename Loop, bool displaced>
  KOKKOS_FUNCTION void operator()(DeformationLoop<Loop, displaced>,
                                  const TeamMember<DeformationLoop<Loop, displaced>> & team,
                                  const Derived & kernel) const;
  /**
   * The team operation called by Kokkos for each team of elements, assembling the Jacobian with
   * respect to the displacement components of an object posed on the current configuration
   */
  template <typename Derived, unsigned int tile>
  KOKKOS_FUNCTION void operator()(DisplacementJacobianLoop<tile>,
                                  const TeamMember<DisplacementJacobianLoop<tile>> & team,
                                  const Derived & kernel) const;
  ///@}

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

template <typename Derived, typename Loop, bool displaced>
KOKKOS_FUNCTION void
VectorKernel::operator()(DeformationLoop<Loop, displaced>,
                         const TeamMember<DeformationLoop<Loop, displaced>> & team,
                         const Derived & kernel) const
{
  precomputeTeamLoop<Loop, displaced>(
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

template <typename Derived, unsigned int tile>
KOKKOS_FUNCTION void
VectorKernel::operator()(DisplacementJacobianLoop<tile>,
                         const TeamMember<DisplacementJacobianLoop<tile>> & team,
                         const Derived & kernel) const
{
  // The league holds one block of teams per component of the residual variable
  const auto & layout = _displacement_layout;
  const ElemThreads elem_threads(
      team, layout.elem_threads, numKokkosBlockElements(), team.league_rank() % layout.block_teams);
  const unsigned int comp = team.league_rank() / layout.block_teams;
  const auto elem = kokkosBlockElementID(elem_threads.item());
  // A reference to libMesh::invalid_uint is not valid in device code
  const unsigned int side = libMesh::invalid_uint;

  // The components of the dispatch share their finite element type, so the datum takes the first
  // as its column variable
  const auto jvar = _deformation.displacements().var(layout.component[0]);

  AssemblyDatum datum(elem,
                      side,
                      kokkosAssembly(),
                      kokkosSystems(),
                      _kokkos_var,
                      jvar,
                      _deformation,
                      std::true_type{},
                      comp);

  const auto scaling_factor = kokkosSystem(datum.sys()).getVariableScalingFactor(datum.ivar());

  assembleDisplacementJacobian<true, tile>(
      kernel,
      team,
      elem_threads,
      layout,
      elem_threads.active(),
      datum,
      [&](const Real local_ke, const unsigned int i, const unsigned int j, const unsigned int var)
      {
        accumulateTaggedElementalMatrix(
            local_ke * scaling_factor, datum.elem().id, i, j, var, datum.comp());
      });
}

} // namespace Moose::Kokkos
