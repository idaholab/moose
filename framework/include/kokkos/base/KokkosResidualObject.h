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
#include "KokkosMaterialPropertyValue.h"
#include "KokkosPrecomputeHooks.h"

#include "MooseVariableBase.h"
#include "ResidualObject.h"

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
  ///@}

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
   * Accumulate local elemental Jacobian contribution to tagged matrices using automatic
   * differentiation (AD)
   * @param local_ke The local elemental Jacobian contribution
   * @param datum The AssemblyDatum object of the current thread
   * @param i The test function DOF index
   * @param comp The variable component
   */
  KOKKOS_FUNCTION void accumulateTaggedElementalMatrix(const DNDerivativeType & local_ke,
                                                       const AssemblyDatum & datum,
                                                       const unsigned int i,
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
   * Accumulate or set local nodal Jacobian contribution to tagged matrices using automatic
   * differentiation (AD)
   * @param add Whether to add or set the local Jacobian
   * @param local_ke The local elemental Jacobian contribution
   * @param node The contiguous node ID
   * @param comp The variable component
   */
  KOKKOS_FUNCTION void accumulateTaggedNodalMatrix(const bool add,
                                                   const DNDerivativeType & local_ke,
                                                   const ContiguousNodeID node,
                                                   const unsigned int comp) const;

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
   * @param object The residual object of the final derived type
   * @param team The team handle
   * @param n_elems The number of elements or sides of the object
   * @param elem_side The callable mapping an element or side index to its contiguous element ID and
   * side index
   */
  template <typename Loop, typename Object, typename Team, typename ElemSide>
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
   * Dispatch the Jacobian of a precompute object
   * @param n_elems The number of elements or sides
   * @param max_qps The maximum number of quadrature points of an element or side
   * @param scalar_jacobian Whether the object supports the off-diagonal scalar Jacobian hooks
   */
  void computePrecomputedJacobian(ThreadID n_elems, unsigned int max_qps, bool scalar_jacobian);

  /**
   * Scratch layout of the current dispatch of a precompute loop
   */
  PrecomputeScratchLayout _precompute_layout;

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
ResidualObject::accumulateTaggedElementalMatrix(const DNDerivativeType & local_ke,
                                                const AssemblyDatum & datum,
                                                const unsigned int i,
                                                const unsigned int comp) const
{
  auto & sys = kokkosSystem(_kokkos_var.sys(comp));
  const auto ivar = _kokkos_var.var(comp);
  auto row = sys.getElemLocalDofIndex(datum.elem().id, i, ivar);
  auto row_constraints = sys.getLocalConstraints(row);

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

        for (unsigned int j = 0; j < local_ke.size(); ++j)
        {
          auto col = local_ke.raw_index(j);
          auto col_constraints = sys.getLocalConstraints(col);

          for (unsigned int cc = 0; cc < ::Kokkos::max(1u, col_constraints.size()); ++cc)
          {
            auto constraint_col =
                sys.localToGlobalDofIndex(col_constraints.size() ? col_constraints[cc].first : col);
            auto weight_col = col_constraints.size() ? col_constraints[cc].second : 1.0;

            ::Kokkos::atomic_add(&sys.getMatrixValue(constraint_row, constraint_col, tag),
                                 weight_row * weight_col * local_ke.raw_at(j));
          }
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

KOKKOS_FUNCTION inline void
ResidualObject::accumulateTaggedNodalMatrix(const bool add,
                                            const DNDerivativeType & local_ke,
                                            const ContiguousNodeID node,
                                            const unsigned int comp) const
{
  auto & sys = kokkosSystem(_kokkos_var.sys(comp));
  auto row = sys.getNodeLocalDofIndex(node, 0, _kokkos_var.var(comp));

  for (unsigned int t = 0; t < _matrix_tags.size(); ++t)
  {
    auto tag = _matrix_tags[t];
    auto & matrix = sys.getMatrix(tag);

    if (sys.isMatrixTagActive(tag))
    {
      if (!add)
        matrix.zero(row);

      for (unsigned int j = 0; j < local_ke.size(); ++j)
      {
        auto col = sys.localToGlobalDofIndex(local_ke.raw_index(j));

        if (add)
          matrix(row, col) += local_ke.raw_at(j);
        else
          matrix(row, col) = local_ke.raw_at(j);
      }
    }
  }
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

template <typename Loop, typename Object, typename Team, typename ElemSide>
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

  AssemblyDatum datum(elem, side, kokkosAssembly(), kokkosSystems(), _kokkos_var, jvar, comp);

  if constexpr (std::is_same_v<Loop, ResidualLoop>)
    object.computeResidualInternal(object, team, elem_threads, active, datum);
  else if constexpr (std::is_same_v<Loop, JacobianLoop>)
    object.computeJacobianInternal(object, team, elem_threads, active, datum);
  else if constexpr (offdiag)
    object.computeOffDiagJacobianInternal(object, team, elem_threads, active, datum);
  else
    object.computeOffDiagJacobianScalarInternal(object, team, elem_threads, active, datum);
}

} // namespace Moose::Kokkos
