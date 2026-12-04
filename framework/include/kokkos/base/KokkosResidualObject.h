//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosDispatcher.h"
#include "KokkosFESystem.h"
#include "KokkosVariableValue.h"
#include "KokkosADAssembly.h"
#include "KokkosMaterialPropertyValue.h"
#include "KokkosDeformation.h"
#include "KokkosPrecomputeHooks.h"

#include "MooseVariableBase.h"
#include "ResidualObject.h"

#include <array>

namespace Moose::Kokkos
{

/**
 * The base class for Kokkos residual objects
 */
class ResidualObject : public ::ResidualObject,
                       public MeshHolder,
                       public AssemblyHolder,
                       public FESystemHolder
{
public:
  static InputParameters validParams();

  /// Whether this object assembles the products of precompute hooks with the test functions
  static constexpr bool uses_precompute_hooks = false;

  /// Whether this object assembles off-diagonal Jacobian contributions of scalar variables
  static constexpr bool supports_scalar_jacobian = false;

  /// Whether this object dispatches its residual computation with teams of elements or sides
  static constexpr bool uses_team_dispatch = false;

  /// Whether the precompute hooks of this object assemble vector test functions
  static constexpr bool uses_vector_test_functions = false;

  /**
   * Constructor
   * @param field_type The MOOSE variable field type
   * @param nodal Whether the residual object is a nodal residual object
   */
  ResidualObject(const InputParameters & parameters,
                 Moose::VarFieldType field_type,
                 bool nodal = false);
  /**
   * Copy constructor for parallel dispatch
   */
  ResidualObject(const ResidualObject & object);

  /**
   * Kokkos function tags
   */
  ///@{
  struct ResidualLoop
  {
  };
  struct JacobianLoop
  {
  };
  struct OffDiagJacobianLoop
  {
  };
  struct OffDiagJacobianScalarLoop
  {
  };
  /// Jacobian with respect to the displacement components of one finite element type of an object
  /// posed on the current configuration, dispatched with teams that each assemble several elements
  /// or sides. Each thread assembles tiles of tile x tile entries.
  template <unsigned int tile>
  struct DisplacementJacobianLoop
  {
  };
  /// Largest tile size of DisplacementJacobianLoop
  static constexpr unsigned int max_displacement_tile = DisplacementScratchLayout::max_tile;
  ///@}
  /**
   * Kokkos function tag of a loop of a precompute or AD object compiled for one deformation.
   * The identity instantiation compiles out the displaced geometry of its Datum.
   * @tparam Loop The function tag of the loop
   * @tparam displaced Whether the loop runs on the current configuration
   */
  template <typename Loop, bool displaced>
  struct DeformationLoop
  {
  };

  virtual const MooseVariableBase & variable() const override
  {
    if (_vars.size() > 1)
      mooseError("variable() was called for a multi-variable Kokkos residual object. Use "
                 "variables() instead.");

    return *_vars[0];
  }

  virtual std::vector<const MooseVariableBase *> variables() const override
  {
    return {_vars.begin(), _vars.end()};
  }

  virtual void computeOffDiagJacobian(unsigned int) override final
  {
    mooseError("computeOffDiagJacobian() is not used for Kokkos residual objects.");
  }
  virtual void computeResidualAndJacobian() override
  {
    computeResidual();
    computeJacobian();
  }

protected:
  /**
   * MOOSE variables
   */
  const std::vector<MooseVariableFieldBase *> _vars;
  /**
   * Kokkos variable
   */
  Variable _kokkos_var;
  /**
   * Deformation that poses the weak form
   */
  Deformation _deformation;
  /**
   * Kokkos thread object
   */
  Thread<> _thread;
  /**
   * Kokkos functor dispatchers
   */
  ///@{
  std::unique_ptr<DispatcherBase> _residual_dispatcher;
  std::unique_ptr<DispatcherBase> _jacobian_dispatcher;
  std::unique_ptr<DispatcherBase> _offdiag_jacobian_dispatcher;
  std::unique_ptr<DispatcherBase> _offdiag_jacobian_scalar_dispatcher;
  /// Dispatcher of the residual and Jacobian of a pointwise AD object
  std::unique_ptr<DispatcherBase> _residual_and_jacobian_dispatcher;
  /// Dispatcher of the residual and Jacobian of a pointwise AD object when a displacement
  /// component is seeded
  std::unique_ptr<DispatcherBase> _displacement_seeded_dispatcher;
  /// Dispatchers of the Jacobian with respect to the displacements of a precompute object on the
  /// current configuration, one per tile size
  std::array<std::unique_ptr<DispatcherBase>, DisplacementScratchLayout::max_tile>
      _displacement_jacobian_dispatchers;
  ///@}

  /**
   * Mesh dimension
   */
  const unsigned int _dimension;

  /**
   * TODO: Move to TransientInterface
   */
  ///@{
  /**
   * Time
   */
  Scalar<Real> _t;
  /**
   * Old time
   */
  Scalar<const Real> _t_old;
  /**
   * The number of the time step
   */
  Scalar<int> _t_step;
  /**
   * Time step size
   */
  Scalar<Real> _dt;
  /**
   * Size of the old time step
   */
  Scalar<Real> _dt_old;
  ///@}

  /**
   * Accumulate local elemental residual contribution to tagged vectors
   * @param local_re The local elemental residual contribution
   * @param elem The contiguous element ID
   * @param i The test function index
   * @param comp The variable component
   */
  KOKKOS_FUNCTION void accumulateTaggedElementalResidual(const Real local_re,
                                                         const ContiguousElementID elem,
                                                         const unsigned int i,
                                                         const unsigned int comp) const;
  /**
   * Accumulate or set local nodal residual contribution to tagged vectors
   * @param add Whether to add or set the local residual
   * @param local_re The local nodal residual contribution
   * @param node The contiguous node ID
   * @param comp The variable component
   */
  KOKKOS_FUNCTION void accumulateTaggedNodalResidual(const bool add,
                                                     const Real local_re,
                                                     const ContiguousNodeID node,
                                                     const unsigned int comp) const;
  /**
   * Accumulate or set local nodal residual contribution to tagged vectors for vector FE variables
   * @param add Whether to add or set the local residual
   * @param local_re The local nodal residual contribution
   * @param node The contiguous node ID
   * @param i The vector component/node-local DOF index
   */
  KOKKOS_FUNCTION void accumulateTaggedVectorNodalResidual(const bool add,
                                                           const Real local_re,
                                                           const ContiguousNodeID node,
                                                           const unsigned int i) const;
  /**
   * Accumulate local elemental Jacobian contribution to tagged matrices
   * @param local_ke The local elemental Jacobian contribution
   * @param elem The contiguous element ID
   * @param i The test function DOF index
   * @param j The trial function DOF index
   * @param jvar The variable number for column
   * @param comp The variable component
   */
  KOKKOS_FUNCTION void accumulateTaggedElementalMatrix(const Real local_ke,
                                                       const ContiguousElementID elem,
                                                       const unsigned int i,
                                                       const unsigned int j,
                                                       const unsigned int jvar,
                                                       const unsigned int comp) const;
  /**
   * Accumulate or set local nodal Jacobian contribution to tagged matrices
   * @param add Whether to add or set the local Jacobian
   * @param local_ke The local nodal Jacobian contribution
   * @param node The contiguous node ID
   * @param jvar The variable number for column
   * @param comp The variable component
   */
  KOKKOS_FUNCTION void accumulateTaggedNodalMatrix(const bool add,
                                                   const Real local_ke,
                                                   const ContiguousNodeID node,
                                                   const unsigned int jvar,
                                                   const unsigned int comp) const;
  /**
   * Accumulate or set local nodal Jacobian contribution to tagged matrices for vector FE variables
   * @param add Whether to add or set the local Jacobian
   * @param local_ke The local nodal Jacobian contribution
   * @param node The contiguous node ID
   * @param i The vector component/node-local DOF index for the row
   * @param j The node-local DOF index for the column
   * @param jvar The variable number for column
   */
  KOKKOS_FUNCTION void accumulateTaggedVectorNodalMatrix(const bool add,
                                                         const Real local_ke,
                                                         const ContiguousNodeID node,
                                                         const unsigned int i,
                                                         const unsigned int j,
                                                         const unsigned int jvar) const;

  /**
   * Assemble one hook family of a precompute object on one element or side of a team,
   * and accumulate the entries into the tagged vectors or matrices
   * @tparam family The hook family
   * @tparam is_vector Whether the object assembles vector test functions
   * @param object The residual object of the final derived type
   * @param team The team handle
   * @param elem_threads The element threads of the thread
   * @param active Whether the element threads assemble their element or side
   * @param datum The AssemblyDatum object of the thread
   */
  template <PrecomputeFamily family, bool is_vector, typename Object, typename Team>
  KOKKOS_FUNCTION void assemblePrecomputed(const Object & object,
                                           const Team & team,
                                           const ElemThreads & elem_threads,
                                           bool active,
                                           AssemblyDatum & datum) const;
  /**
   * The parallel computation bodies of a precompute object, which a derived class may hide by
   * defining methods with the same signature as inlined public methods
   * @param object The residual object of the final derived type
   * @param team The team handle
   * @param elem_threads The element threads of the thread
   * @param active Whether the element threads assemble their element or side
   * @param datum The AssemblyDatum object of the thread
   */
  ///@{
  template <typename Derived, typename Team>
  KOKKOS_FUNCTION void computeResidualInternal(const Derived & object,
                                               const Team & team,
                                               const ElemThreads & elem_threads,
                                               bool active,
                                               AssemblyDatum & datum) const;
  template <typename Derived, typename Team>
  KOKKOS_FUNCTION void computeJacobianInternal(const Derived & object,
                                               const Team & team,
                                               const ElemThreads & elem_threads,
                                               bool active,
                                               AssemblyDatum & datum) const;
  template <typename Derived, typename Team>
  KOKKOS_FUNCTION void computeOffDiagJacobianInternal(const Derived & object,
                                                      const Team & team,
                                                      const ElemThreads & elem_threads,
                                                      bool active,
                                                      AssemblyDatum & datum) const;
  template <typename Derived, typename Team>
  KOKKOS_FUNCTION void computeOffDiagJacobianScalarInternal(const Derived & object,
                                                            const Team & team,
                                                            const ElemThreads & elem_threads,
                                                            bool active,
                                                            AssemblyDatum & datum) const;
  ///@}

  /**
   * The team operation of a loop of a precompute object. A team assembles several elements or
   * sides, each with its element threads, of one block. A block is one variable component and one
   * column variable: the component itself for the residual and the Jacobian, and each coupled field
   * or scalar variable for the off-diagonal Jacobians. The component and the column variable are
   * invariant over the elements or sides of a team, so the team gets them from its league rank.
   * The blocks of one component are consecutive.
   * @tparam Loop The function tag of the loop
   * @tparam displaced Whether the loop runs on the current configuration
   * @param object The residual object of the final derived type
   * @param team The team handle
   * @param n_elems The number of elements or sides of the object
   * @param elem_side The callable mapping an element or side index to its contiguous element ID and
   * side index
   */
  template <typename Loop, bool displaced, typename Object, typename Team, typename ElemSide>
  KOKKOS_FUNCTION void precomputeTeamLoop(const Object & object,
                                          const Team & team,
                                          ThreadID n_elems,
                                          ElemSide elem_side) const;

  /**
   * Dispatch the residual of a precompute object
   * @param n_elems The number of elements or sides
   * @param max_qps The maximum number of quadrature points of an element or side
   */
  void computePrecomputedResidual(ThreadID n_elems, unsigned int max_qps);
  /**
   * Dispatch the Jacobian of a precompute object, including the Jacobian with respect to the
   * displacements of an object posed on the current configuration
   * @param n_elems The number of elements or sides
   * @param max_qps The maximum number of quadrature points of an element or side
   * @param scalar_jacobian Whether the object supports the off-diagonal scalar Jacobian hooks
   */
  void computePrecomputedJacobian(ThreadID n_elems, unsigned int max_qps, bool scalar_jacobian);

  /**
   * Scratch layout of the current dispatch of a precompute loop
   */
  PrecomputeScratchLayout _precompute_layout;

  /**
   * Assemble the residual and the Jacobian of a pointwise AD residual object on one element or side
   * of a team. At each quadrature point, the hooks of the object give the residual coefficients of
   * the test function value and gradient, which the scratch stores with their derivatives with
   * respect to the slots:
   *
   *   R_i = sum_qp (f_v psi_i + f_g . grad_xi psi_i)
   *
   * where f_g is the gradient coefficient pulled back to the reference element. The Jacobian with
   * respect to the DOFs j of a column variable contracts in two stages:
   *
   *   C_t(qp, j) = sum_s df_t/ds dq_s/dU_j
   *   J_ij       = sum_qp (C_v(qp, j) psi_i + C_g(qp, j) . grad_xi psi_i)
   *
   * where the slots s of the variable hold its value (dq/dU_j = phi_j) or its gradient on the
   * reference configuration, whose derivatives the scratch stores mapped to the reference element
   * (dq_k/dU_j = d phi_j / d xi_k). Each entry of a column accumulates once per chunk of quadrature
   * points.
   * @tparam ADDatum The AD datum type of the instantiation, which fixes the number of derivative
   * slots. In the instantiation carrying the displacement derivatives, the dual slots hold
   * intermediate quantities, which the chain rule maps to the true slots.
   * @param object The residual object of the final derived type
   * @param team The team handle
   * @param elem_threads The element threads that assemble the element or side
   * @param datum The AD datum of the element or side for the current thread
   * @param table The slot table of the component of the residual variable of the team
   * @param computing_residual Whether to assemble the residual
   * @param computing_jacobian Whether to assemble the Jacobian
   *
   * The function is force-inlined, together with evaluateADTerms. The compiler declines to inline
   * it because of its size. A separate device function would take the AD datum by reference and
   * place it in local memory.
   */
  template <typename Object, typename Team, typename ADDatum>
  KOKKOS_FORCEINLINE_FUNCTION void assembleADTerms(const Object & object,
                                                   const Team & team,
                                                   const ADElemThreads & elem_threads,
                                                   ADDatum & datum,
                                                   const ADSlotTable & table,
                                                   bool computing_residual,
                                                   bool computing_jacobian) const;

  /**
   * Dispatch a team operation of a pointwise AD residual object, whose teams each assemble several
   * elements or sides of one component of the residual variable
   * @param dispatcher The team dispatcher
   * @param n_items The number of elements or sides
   * @param max_qps The maximum number of quadrature points of an element or side
   * @param slots The number of true slots of the scratch layout
   * @param tables The slot table of each component of the residual variable, whose column variables
   * size the Jacobian contraction
   */
  void dispatchADTeams(DispatcherBase & dispatcher,
                       ThreadID n_items,
                       unsigned int max_qps,
                       unsigned int slots,
                       const ADSlotTables & tables);

  /**
   * Scratch layout of the current dispatch of a pointwise AD residual object
   */
  ADScratchLayout _ad_layout;

  /**
   * Scratch layout of the current dispatch of DisplacementJacobianLoop
   */
  DisplacementScratchLayout _displacement_layout;

  /**
   * Dispatch the Jacobian with respect to the displacement components of a precompute object posed
   * on the current configuration, with teams that each assemble several elements or sides. One
   * dispatch assembles the components of one finite element type.
   * @param n_items The number of elements or sides
   * @param max_qps The maximum number of quadrature points of an element or side
   */
  void dispatchDisplacementJacobian(ThreadID n_items, unsigned int max_qps);

  /**
   * Build the dispatcher of a loop of a precompute or AD object compiled for its deformation
   * @tparam Loop The function tag of the loop
   * @param object The pointer to the functor of the final derived type
   * @returns The dispatcher
   */
  template <typename Loop>
  std::unique_ptr<DispatcherBase> buildDeformationDispatcher(const void * object) const;
  /**
   * Get whether a precompute object defines the hooks that a loop assembles
   * @tparam Loop The function tag of the loop
   * @returns Whether the object defines the hooks
   */
  template <typename Loop>
  bool hasDeformationUserMethod() const
  {
    return DispatcherRegistry::hasUserMethod<DeformationLoop<Loop, false>>(type());
  }

private:
  /**
   * Get the MOOSE variables from the 'variable' or 'variables' parameter
   * @param field_type The expected field type of the variables
   * @returns The MOOSE variables
   */
  std::vector<MooseVariableFieldBase *> getMooseVariables(Moose::VarFieldType field_type);

  /**
   * Dispatch one hook family of a precompute object over its elements or sides, the variable
   * components, and the column variables of the family
   * @param dispatcher The team dispatcher of the loop
   * @param family The hook family
   * @param n_elems The number of elements or sides
   * @param max_qps The maximum number of quadrature points of an element or side
   * @param columns The column variables of each component. The residual and the Jacobian have the
   * component alone.
   */
  void dispatchPrecomputed(DispatcherBase & dispatcher,
                           PrecomputeFamily family,
                           ThreadID n_elems,
                           unsigned int max_qps,
                           const std::vector<std::vector<unsigned int>> & columns);

  /**
   * Build the element-to-CSR maps of the Jacobian blocks of the variable components and their
   * column variables
   * @param columns The column variable numbers of each component
   */
  void requestElemCsrMaps(const std::vector<std::vector<unsigned int>> & columns);

  /**
   * Tags this object operates on. They are mutable because the copy constructor caches the tag
   * sets of the copied object across copies.
   */
  ///@{
  mutable Array<TagID> _vector_tags;
  mutable Array<TagID> _matrix_tags;
  ///@}
};

KOKKOS_FUNCTION inline void
ResidualObject::accumulateTaggedElementalResidual(const Real local_re,
                                                  const ContiguousElementID elem,
                                                  const unsigned int i,
                                                  const unsigned int comp) const
{
  if (!local_re)
    return;

  auto & sys = kokkosSystem(_kokkos_var.sys(comp));
  auto dof = sys.getElemLocalDofIndex(elem, i, _kokkos_var.var(comp));
  auto constraints = sys.getLocalConstraints(dof);

  for (unsigned int t = 0; t < _vector_tags.size(); ++t)
  {
    auto tag = _vector_tags[t];

    if (sys.isResidualTagActive(tag))
    {
      if (constraints.size())
        for (unsigned int c = 0; c < constraints.size(); ++c)
        {
          auto [constraint_dof, weight] = constraints[c];

          ::Kokkos::atomic_add(&sys.getVectorDofValue(constraint_dof, tag), weight * local_re);
        }
      else
        ::Kokkos::atomic_add(&sys.getVectorDofValue(dof, tag), local_re);
    }
  }
}

KOKKOS_FUNCTION inline void
ResidualObject::accumulateTaggedNodalResidual(const bool add,
                                              const Real local_re,
                                              const ContiguousNodeID node,
                                              const unsigned int comp) const
{
  if (!local_re && add)
    return;

  auto & sys = kokkosSystem(_kokkos_var.sys(comp));
  auto dof = sys.getNodeLocalDofIndex(node, 0, _kokkos_var.var(comp));

  for (unsigned int t = 0; t < _vector_tags.size(); ++t)
  {
    auto tag = _vector_tags[t];

    if (sys.isResidualTagActive(tag))
    {
      if (add)
        sys.getVectorDofValue(dof, tag) += local_re;
      else
        sys.getVectorDofValue(dof, tag) = local_re;
    }
  }
}

KOKKOS_FUNCTION inline void
ResidualObject::accumulateTaggedVectorNodalResidual(const bool add,
                                                    const Real local_re,
                                                    const ContiguousNodeID node,
                                                    const unsigned int i) const
{
  if (!local_re && add)
    return;

  auto & sys = kokkosSystem(_kokkos_var.sys());
  auto dof = sys.getNodeLocalDofIndex(node, i, _kokkos_var.var());

  for (unsigned int t = 0; t < _vector_tags.size(); ++t)
  {
    auto tag = _vector_tags[t];

    if (sys.isResidualTagActive(tag))
    {
      if (add)
        sys.getVectorDofValue(dof, tag) += local_re;
      else
        sys.getVectorDofValue(dof, tag) = local_re;
    }
  }
}

KOKKOS_FUNCTION inline void
ResidualObject::accumulateTaggedElementalMatrix(const Real local_ke,
                                                const ContiguousElementID elem,
                                                const unsigned int i,
                                                const unsigned int j,
                                                const unsigned int jvar,
                                                const unsigned int comp) const
{
  if (!local_ke)
    return;

  auto & sys = kokkosSystem(_kokkos_var.sys(comp));
  const auto ivar = _kokkos_var.var(comp);
  auto row = sys.getElemLocalDofIndex(elem, i, ivar);
  auto col = sys.isScalarVariable(jvar) ? sys.getScalarLocalDofIndex(j, jvar)
                                        : sys.getElemLocalDofIndex(elem, j, jvar);
  auto col_global = sys.localToGlobalDofIndex(col);
  auto row_constraints = sys.getLocalConstraints(row);
  auto col_constraints = sys.getLocalConstraints(col);

  // Without constraints, the element-to-CSR map gives the entry position without a column search
  if (!row_constraints.size() && !col_constraints.size())
    if (const auto offset = sys.getElemCsrOffset(elem, i, j, ivar, jvar); offset != -1)
    {
      // The tag count is small and known only at run time. Unrolling copies the tag checks, the
      // matrix load, and the atomic per unrolled iteration, which grows the code with no gain.
#pragma unroll 1
      for (unsigned int t = 0; t < _matrix_tags.size(); ++t)
      {
        auto tag = _matrix_tags[t];

        if (sys.isMatrixTagActive(tag) && !sys.hasNodalBCMatrixTag(row, tag))
          ::Kokkos::atomic_add(&sys.getMatrix(tag).rowEntry(row, offset), local_ke);
      }

      return;
    }

  for (unsigned int t = 0; t < _matrix_tags.size(); ++t)
  {
    auto tag = _matrix_tags[t];

    if (sys.isMatrixTagActive(tag))
    {
      for (unsigned int rc = 0; rc < ::Kokkos::max(1u, row_constraints.size()); ++rc)
      {
        auto constraint_row = row_constraints.size() ? row_constraints[rc].first : row;
        auto weight_row = row_constraints.size() ? row_constraints[rc].second : 1.0;

        if (sys.hasNodalBCMatrixTag(constraint_row, tag))
          continue;

        for (unsigned int cc = 0; cc < ::Kokkos::max(1u, col_constraints.size()); ++cc)
        {
          auto constraint_col = col_constraints.size()
                                    ? sys.localToGlobalDofIndex(col_constraints[cc].first)
                                    : col_global;
          auto weight_col = col_constraints.size() ? col_constraints[cc].second : 1.0;

          ::Kokkos::atomic_add(&sys.getMatrixValue(constraint_row, constraint_col, tag),
                               weight_row * weight_col * local_ke);
        }
      }
    }
  }
}

KOKKOS_FUNCTION inline void
ResidualObject::accumulateTaggedNodalMatrix(const bool add,
                                            const Real local_ke,
                                            const ContiguousNodeID node,
                                            const unsigned int jvar,
                                            const unsigned int comp) const
{
  if (!local_ke && add)
    return;

  auto & sys = kokkosSystem(_kokkos_var.sys(comp));
  auto row = sys.getNodeLocalDofIndex(node, 0, _kokkos_var.var(comp));
  auto col = sys.getNodeGlobalDofIndex(node, 0, jvar);

  for (unsigned int t = 0; t < _matrix_tags.size(); ++t)
  {
    auto tag = _matrix_tags[t];

    if (sys.isMatrixTagActive(tag))
    {
      auto & matrix = sys.getMatrix(tag);

      if (add)
        matrix(row, col) += local_ke;
      else
      {
        matrix.zero(row);
        matrix(row, col) = local_ke;
      }
    }
  }
}

KOKKOS_FUNCTION inline void
ResidualObject::accumulateTaggedVectorNodalMatrix(const bool add,
                                                  const Real local_ke,
                                                  const ContiguousNodeID node,
                                                  const unsigned int i,
                                                  const unsigned int j,
                                                  const unsigned int jvar) const
{
  if (!local_ke && add)
    return;

  auto & sys = kokkosSystem(_kokkos_var.sys());
  auto row = sys.getNodeLocalDofIndex(node, i, _kokkos_var.var());
  auto col = sys.getNodeGlobalDofIndex(node, j, jvar);

  for (unsigned int t = 0; t < _matrix_tags.size(); ++t)
  {
    auto tag = _matrix_tags[t];

    if (sys.isMatrixTagActive(tag))
    {
      auto & matrix = sys.getMatrix(tag);

      if (add)
        matrix(row, col) += local_ke;
      else
      {
        matrix.zero(row);
        matrix(row, col) = local_ke;
      }
    }
  }
}

template <typename Loop>
std::unique_ptr<DispatcherBase>
ResidualObject::buildDeformationDispatcher(const void * object) const
{
  return _deformation.displaced()
             ? DispatcherRegistry::build<DeformationLoop<Loop, true>>(object, type())
             : DispatcherRegistry::build<DeformationLoop<Loop, false>>(object, type());
}

template <PrecomputeFamily family, bool is_vector, typename Object, typename Team>
KOKKOS_FUNCTION void
ResidualObject::assemblePrecomputed(const Object & object,
                                    const Team & team,
                                    const ElemThreads & elem_threads,
                                    const bool active,
                                    AssemblyDatum & datum) const
{
  const auto scaling_factor = kokkosSystem(datum.sys()).getVariableScalingFactor(datum.ivar());

  assemblePrecomputedTerms<family, is_vector>(
      object,
      team,
      elem_threads,
      _precompute_layout,
      active,
      datum,
      [&](const Real local, const unsigned int i, const unsigned int j)
      {
        if constexpr (family == PrecomputeFamily::Residual)
          accumulateTaggedElementalResidual(
              local * scaling_factor, datum.elem().id, i, datum.comp());
        else
          accumulateTaggedElementalMatrix(
              local * scaling_factor, datum.elem().id, i, j, datum.jvar(), datum.comp());
      });
}

template <typename Derived, typename Team>
KOKKOS_FUNCTION void
ResidualObject::computeResidualInternal(const Derived & object,
                                        const Team & team,
                                        const ElemThreads & elem_threads,
                                        const bool active,
                                        AssemblyDatum & datum) const
{
  assemblePrecomputed<PrecomputeFamily::Residual, Derived::uses_vector_test_functions>(
      object, team, elem_threads, active, datum);
}

template <typename Derived, typename Team>
KOKKOS_FUNCTION void
ResidualObject::computeJacobianInternal(const Derived & object,
                                        const Team & team,
                                        const ElemThreads & elem_threads,
                                        const bool active,
                                        AssemblyDatum & datum) const
{
  assemblePrecomputed<PrecomputeFamily::Jacobian, Derived::uses_vector_test_functions>(
      object, team, elem_threads, active, datum);
}

template <typename Derived, typename Team>
KOKKOS_FUNCTION void
ResidualObject::computeOffDiagJacobianInternal(const Derived & object,
                                               const Team & team,
                                               const ElemThreads & elem_threads,
                                               const bool active,
                                               AssemblyDatum & datum) const
{
  assemblePrecomputed<PrecomputeFamily::OffDiagJacobian, Derived::uses_vector_test_functions>(
      object, team, elem_threads, active, datum);
}

template <typename Derived, typename Team>
KOKKOS_FUNCTION void
ResidualObject::computeOffDiagJacobianScalarInternal(const Derived & object,
                                                     const Team & team,
                                                     const ElemThreads & elem_threads,
                                                     const bool active,
                                                     AssemblyDatum & datum) const
{
  assemblePrecomputed<PrecomputeFamily::OffDiagJacobianScalar,
                      Derived::uses_vector_test_functions>(
      object, team, elem_threads, active, datum);
}

template <typename Loop, bool displaced, typename Object, typename Team, typename ElemSide>
KOKKOS_FUNCTION void
ResidualObject::precomputeTeamLoop(const Object & object,
                                   const Team & team,
                                   const ThreadID n_elems,
                                   ElemSide elem_side) const
{
  constexpr bool offdiag = std::is_same_v<Loop, OffDiagJacobianLoop>;
  constexpr bool scalar = std::is_same_v<Loop, OffDiagJacobianScalarLoop>;

  // The components of a multi-variable object share their system and their coupling counts
  const auto & sys = kokkosSystem(_kokkos_var.sys());

  ThreadID n_columns = 1;
  if constexpr (offdiag)
    n_columns = sys.getFieldCoupling(_kokkos_var.var()).size();
  else if constexpr (scalar)
    n_columns = sys.getScalarCoupling(_kokkos_var.var()).size();

  const auto & layout = _precompute_layout;
  const ThreadID block = team.league_rank() / layout.block_teams;
  const ElemThreads elem_threads(
      team, layout.elem_threads, n_elems, team.league_rank() % layout.block_teams);
  const auto comp = block / n_columns;
  [[maybe_unused]] const auto column = block % n_columns;
  const auto elem_side_id = elem_side(elem_threads.item());
  const auto elem = elem_side_id.first;
  const auto side = elem_side_id.second;

  const auto ivar = _kokkos_var.var(comp);
  auto jvar = ivar;
  if constexpr (offdiag)
    jvar = sys.getFieldCoupling(ivar)[column];
  else if constexpr (scalar)
    jvar = sys.getScalarCoupling(ivar)[column];

  // Element threads whose column variable is inactive on its subdomain still reach the barriers
  bool active = elem_threads.active();
  if constexpr (offdiag || scalar)
    active = active && sys.isVariableActive(jvar, kokkosMesh().getElementInfo(elem).subdomain);

  AssemblyDatum datum(elem,
                      side,
                      kokkosAssembly(),
                      kokkosSystems(),
                      _kokkos_var,
                      jvar,
                      _deformation,
                      std::bool_constant<displaced>{},
                      comp);

  if constexpr (std::is_same_v<Loop, ResidualLoop>)
    object.computeResidualInternal(object, team, elem_threads, active, datum);
  else if constexpr (std::is_same_v<Loop, JacobianLoop>)
    object.computeJacobianInternal(object, team, elem_threads, active, datum);
  else if constexpr (offdiag)
    object.computeOffDiagJacobianInternal(object, team, elem_threads, active, datum);
  else
    object.computeOffDiagJacobianScalarInternal(object, team, elem_threads, active, datum);
}

template <typename Object, typename Team, typename ADDatum>
KOKKOS_FORCEINLINE_FUNCTION void
ResidualObject::assembleADTerms(const Object & object,
                                const Team & team,
                                const ADElemThreads & elem_threads,
                                ADDatum & datum,
                                const ADSlotTable & table,
                                const bool computing_residual,
                                const bool computing_jacobian) const
{
  constexpr auto term_size = ADScratchLayout::term_size;
  constexpr auto slots = ADDatum::slots;

  // The scratch holds the derivatives with respect to the true slots. Outside the displaced
  // instantiation, the dual slots are the true slots.
  const auto & layout = _ad_layout;
  KOKKOS_ASSERT(ADDatum::chained || layout.slots == slots);
  const auto qp_size = ADScratchLayout::qpSize(ADDatum::chained ? layout.slots : slots);

  const auto n_qps = datum.n_qps();
  const auto elem_reals = layout.elemReals();
  const ADScratchView team_scratch(team.team_scratch(0), elem_threads.count() * elem_reals);
  const ADScratchView scratch(&team_scratch(elem_threads.index() * elem_reals),
                              elem_reals);

  // The element threads stride over a range, which element threads without an element or side
  // skip
  auto elem_threads_for = [&](const unsigned int n, auto && body)
  {
    if (elem_threads.active())
      for (unsigned int k = elem_threads.rank(); k < n; k += elem_threads.size())
        body(k);
  };

  // Each thread evaluates its quadrature points with its own datum, whose geometry cache is
  // thread-private
  if (elem_threads.active())
    for (unsigned int qp = elem_threads.rank(); qp < n_qps; qp += elem_threads.size())
      evaluateADTerms(object, datum, table, layout.slots, qp, &scratch(qp * qp_size));
  team.team_barrier();

  const auto & assembly = datum.assembly();
  const auto & elem = datum.elem();
  const auto side = datum.side();
  const auto ife = datum.ife();
  const auto n_idofs = datum.n_idofs();
  const auto comp = datum.comp();
  const auto & sys = kokkosSystem(datum.sys());
  const auto scaling_factor = sys.getVariableScalingFactor(datum.ivar());

  // Shape function value and reference gradient of an FE type at a quadrature point
  auto phi = [&](const unsigned int fe, const unsigned int i, const unsigned int qp) -> Real
  {
    return side == libMesh::invalid_uint
               ? assembly.getPhi(elem.subdomain, elem.type, fe)(i, qp)
               : assembly.getPhiFace(elem.subdomain, elem.type, fe)(side)(i, qp);
  };
  auto grad_phi = [&](const unsigned int fe, const unsigned int i, const unsigned int qp) -> Real3
  {
    return side == libMesh::invalid_uint
               ? assembly.getGradPhi(elem.subdomain, elem.type, fe)(i, qp)
               : assembly.getGradPhiFace(elem.subdomain, elem.type, fe)(side)(i, qp);
  };

  // Contract the term set at a quadrature point with test function i
  auto contract = [&](const Real * const terms, const unsigned int i, const unsigned int qp)
  {
    return contractADTerms<Object, ADDatum>(
        terms,
        [&] { return phi(ife, i, qp); },
        [&] { return grad_phi(ife, i, qp); });
  };

  // With one slice, each thread sums the quadrature points of its test functions alone
  const auto n_slices = layout.residual_slices;
  if (computing_residual && n_slices == 1)
    elem_threads_for(n_idofs,
                     [&](const unsigned int i)
                     {
                       Real local_re = 0;
                       for (unsigned int qp = 0; qp < n_qps; ++qp)
                         local_re += contract(&scratch(qp * qp_size), i, qp);
                       accumulateTaggedElementalResidual(
                           local_re * scaling_factor, elem.id, i, comp);
                     });

  if constexpr (slots > 0)
    if (computing_jacobian)
    {
      Real * const planes = &scratch(layout.jacobianOffset());
      const auto plane = layout.jacobianPlane();
      const auto chunk = layout.qp_chunk;
      KOKKOS_ASSERT(chunk > 0);
      // Every element or side runs the same number of chunks, so that the team barriers match
      const auto n_chunks = (layout.max_qps + chunk - 1) / chunk;

      for (unsigned int b = 0; b < table.numBlocks(); ++b)
      {
        // The first block of a variable leads its column
        const auto & lead = table.block(b);
        bool leads = true;
        for (unsigned int c = 0; c < b; ++c)
          if (table.block(c).var == lead.var)
            leads = false;
        if (!leads)
          continue;

        const auto jfe = sys.getFETypeID(lead.var);
        const auto n_jdofs = assembly.getNumDofs(elem.type, jfe);

        for (unsigned int ch = 0; ch < n_chunks; ++ch)
        {
          const auto qp_begin = ch * chunk;
          const auto n_chunk_qps = qp_begin < n_qps ? ::Kokkos::min(chunk, n_qps - qp_begin) : 0u;

          // Stage 1: contract the slot derivatives of the column with the trial functions
          elem_threads_for(n_chunk_qps * n_jdofs,
                           [&](const unsigned int qj)
                           {
                             const auto q = qj / n_jdofs;
                             const auto j = qj % n_jdofs;
                             const auto trial_phi = phi(jfe, j, qp_begin + q);
                             const auto trial_grad = grad_phi(jfe, j, qp_begin + q);
                             const Real * const derivatives = &scratch((qp_begin + q) * qp_size);
                             Real c[term_size] = {0, 0, 0, 0};

                             for (unsigned int s = b; s < table.numBlocks(); ++s)
                             {
                               const auto & block = table.block(s);
                               if (block.var != lead.var)
                                 continue;

                               const Real * const d = derivatives + term_size * (1 + block.first);
                               if (block.gradient)
                                 for (unsigned int k = 0; k < AD_GRADIENT_SLOTS; ++k)
                                   for (unsigned int t = 0; t < term_size; ++t)
                                     c[t] += d[term_size * k + t] * trial_grad(k);
                               else
                                 for (unsigned int t = 0; t < term_size; ++t)
                                   c[t] += d[t] * trial_phi;
                             }

                             for (unsigned int t = 0; t < term_size; ++t)
                               planes[t * plane + qj] = c[t];
                           });
          team.team_barrier();

          // Stage 2: contract with the test functions
          if (n_chunk_qps)
            elem_threads_for(n_idofs * n_jdofs,
                             [&](const unsigned int ij)
                             {
                               const auto i = ij / n_jdofs;
                               const auto j = ij % n_jdofs;
                               Real local_ke = 0;

                               // The Jacobian contracts every term, also the zero term of an absent
                               // hook
                               for (unsigned int q = 0; q < n_chunk_qps; ++q)
                               {
                                 const Real * const cq = planes + q * n_jdofs + j;
                                 const Real test_phi = phi(ife, i, qp_begin + q);
                                 const Real3 test_grad = grad_phi(ife, i, qp_begin + q);
                                 local_ke += cq[0] * test_phi + cq[plane] * test_grad(0) +
                                             cq[2 * plane] * test_grad(1) +
                                             cq[3 * plane] * test_grad(2);
                               }

                               accumulateTaggedElementalMatrix(
                                   local_ke * scaling_factor, elem.id, i, j, lead.var, comp);
                             });
          team.team_barrier();
        }
      }
    }

  // With several slices, the residual of test function i sums over the quadrature points in
  // slices, one thread per (i, slice), so that the element threads beyond the test function
  // count share the sum. The partial sums then overwrite the quadrature point scratch, after the
  // Jacobian has read it. The slice count is uniform over the dispatch, so all element threads of a
  // team reach the barriers.
  if (computing_residual && n_slices > 1)
  {
    KOKKOS_ASSERT(n_slices * n_idofs <= elem_threads.size());
    Real partial = 0;

    elem_threads_for(n_idofs * n_slices,
                     [&](const unsigned int k)
                     {
                       const auto i = k % n_idofs;
                       for (unsigned int qp = k / n_idofs; qp < n_qps; qp += n_slices)
                         partial += contract(&scratch(qp * qp_size), i, qp);
                     });

    team.team_barrier();
    if (elem_threads.active() && elem_threads.rank() < n_idofs * n_slices)
      scratch(elem_threads.rank()) = partial;
    team.team_barrier();

    elem_threads_for(n_idofs,
                     [&](const unsigned int i)
                     {
                       Real local_re = 0;
                       for (unsigned int p = 0; p < n_slices; ++p)
                         local_re += scratch(p * n_idofs + i);
                       accumulateTaggedElementalResidual(
                           local_re * scaling_factor, elem.id, i, comp);
                     });
  }
}

} // namespace Moose::Kokkos
