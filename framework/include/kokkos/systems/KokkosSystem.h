//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosTypes.h"
#include "KokkosVector.h"
#include "KokkosMatrix.h"
#include "PerfGraphInterface.h"
#include "KokkosMesh.h"

#include "libmesh/communicator.h"

#include <limits>

class MooseMesh;
class SystemBase;

namespace Moose::Kokkos
{

/**
 * The Kokkos base system class. Each system in MOOSE has a corresponding Kokkos
 * base system.
 */
class System : public PerfGraphInterface, public MeshHolder
{
public:
  /**
   * Constructor
   * @param system The associated MOOSE system
   */
  System(SystemBase & system);

  /**
   * Defaulted copy constructor
   * Used by FESystem in mixed FE+FV simulations.
   */
  System(const System & src) = default;

  /**
   * CSR format sparsity data
   */
  struct Sparsity
  {
    Array<PetscInt> col_idx;
    Array<PetscInt> row_ptr;
  };

#ifdef MOOSE_KOKKOS_SCOPE
  /**
   * Synchronize the active tagged vectors and matrices between host and device
   * @param dir Copy direction
   */
  void sync(const MemcpyType dir);
  /**
   * Synchronize the specified tagged vectors between host and device
   * @param tags The vector tags
   * @param dir Copy direction
   */
  ///@{
  void sync(const std::set<TagID> & tags, const MemcpyType dir);
  void sync(const std::vector<TagID> & tags, const MemcpyType dir);
  void sync(const TagID tag, const MemcpyType dir);
  ///@}

  /**
   * Set the active variables
   * @param vars The active MOOSE variables
   */
  void setActiveVariables(const std::set<MooseVariableFieldBase *> & vars);

  /**
   * Set the active solution tags
   * @param tags The active solution tags
   */
  void setActiveSolutionTags(const std::set<TagID> & tags);

  /**
   * Set the active residual tags
   * @param tags The active residual tags
   */
  void setActiveResidualTags(const std::set<TagID> & tags);

  /**
   * Set the active matrix tags
   * @param vars The active matrix tags
   */
  void setActiveMatrixTags(const std::set<TagID> & tags);

  /**
   * Clear the cached active variables
   */
  void clearActiveVariables() { _active_variables.destroy(); }

  /**
   * Clear the cached active solution tags
   */
  void clearActiveSolutionTags() { _active_solution_tags.destroy(); }

  /**
   * Clear the cached active residual tags
   */
  void clearActiveResidualTags()
  {
    _active_residual_tags.destroy();
    _residual_tag_active = false;
  }

  /**
   * Clear the cached active matrix tags
   */
  void clearActiveMatrixTags()
  {
    _active_matrix_tags.destroy();
    _matrix_tag_active = false;
  }

  /**
   * Get the MOOSE system
   * @returns The MOOSE system
   */
  ///@{
  SystemBase & getSystem() { return _system; }
  const SystemBase & getSystem() const { return _system; }
  ///@}

  /**
   * Get the libMesh DOF map
   * @returns The libMesh DOF map
   */
  const libMesh::DofMap & getDofMap() const { return _dof_map; }

  /**
   * Get the libMesh communicator
   * @returns The libMesh communicator
   */
  const Parallel::Communicator & getComm() const { return _comm; }

  /**
   * Get the list of local DOF indices to communicate
   * @returns The list of local DOF indices to communicate
   */
  const Array<Array<dof_id_type>> & getLocalCommList() const { return _local_comm_list; }

  /**
   * Get the list of ghost DOF indices to communicate
   * @returns The list of ghost DOF indices to communicate
   */
  const Array<Array<dof_id_type>> & getGhostCommList() const { return _ghost_comm_list; }

  /**
   * Get the sparisty pattern data
   * @returns The sparisty pattern data
   */
  const Sparsity & getSparsity() const { return _sparsity; }

  /**
   * Build the COO index arrays describing the sparsity pattern
   *
   * PETSc consumes these arrays destructively, so a fresh pair is needed for each matrix
   * preallocated from this system.  The arrays are resized to the number of nonzeros and fully
   * overwritten, which lets one allocation be reused across the matrices.
   *
   * @param coo_i The row index of each nonzero
   * @param coo_j The column index of each nonzero
   */
  void buildCooIndices(std::vector<PetscInt> & coo_i, std::vector<PetscInt> & coo_j) const;

  /**
   * Check whether a variable is scalar
   * @param var The variable number
   * @returns Whether the variable is scalar
   */
  KOKKOS_FUNCTION bool isScalarVariable(unsigned int var) const { return _var_is_scalar[var]; }

  /**
   * Get the equation scaling factor of a variable
   * @param var The variable number
   * @returns The scaling factor
   */
  KOKKOS_FUNCTION Real getVariableScalingFactor(unsigned int var) const
  {
    return _var_scaling_factor[var];
  }

  /**
   * Check whether a variable is active on a subdomain
   * @param var The variable number
   * @param subdomain The contiguous subdomain ID
   * @returns Whether the variable is active
   */
  KOKKOS_FUNCTION bool isVariableActive(unsigned int var, ContiguousSubdomainID subdomain) const
  {
    return _var_subdomain_active(var, subdomain);
  }

  /**
   * Check whether a residual tag is active
   * @param tag The residual tag
   * @returns Whether the residual tag is active
   */
  KOKKOS_FUNCTION bool isResidualTagActive(TagID tag) const { return _residual_tag_active[tag]; }

  /**
   * Check whether a matrix tag is active
   * @param tag The matrix tag
   * @returns Whether the matrix tag is active
   */
  KOKKOS_FUNCTION bool isMatrixTagActive(TagID tag) const { return _matrix_tag_active[tag]; }

  /**
   * Get the number of local DOFs
   * @returns The number of local DOFs
   */
  KOKKOS_FUNCTION dof_id_type getNumLocalDofs() const { return _num_local_dofs; }

  /**
   * Get the number of ghost DOFs
   * @returns The number of ghost DOFs
   */
  KOKKOS_FUNCTION dof_id_type getNumGhostDofs() const { return _num_ghost_dofs; }

  /**
   * Get the number of DOFs of a scalar variable
   * @param var The variable number
   * @returns The number of scalar DOFs
   */
  KOKKOS_FUNCTION unsigned int getNumScalarDofs(unsigned int var) const
  {
    return _scalar_dof_index[var].size();
  }

  /**
   * Get the local DOF index of a variable for an element
   * @param elem The contiguous element ID
   * @param i The element-local DOF index
   * @param var The variable number
   * @returns The local DOF index
   */
  KOKKOS_FUNCTION dof_id_type getElemLocalDofIndex(ContiguousElementID elem,
                                                   unsigned int i,
                                                   unsigned int var) const
  {
    return _local_elem_dof_index[var](i, elem);
  }

  /**
   * Get the local DOF index of a scalar variable
   * @param i The scalar DOF index
   * @param var The variable number
   * @returns The local DOF index
   */
  KOKKOS_FUNCTION dof_id_type getScalarLocalDofIndex(unsigned int i, unsigned int var) const
  {
    return _scalar_dof_index[var][i];
  }

  /**
   * Get the global DOF index of a variable for an element
   * @param elem The contiguous element ID
   * @param i The element-local DOF index
   * @param var The variable number
   * @returns The global DOF index
   */
  KOKKOS_FUNCTION dof_id_type getElemGlobalDofIndex(ContiguousElementID elem,
                                                    unsigned int i,
                                                    unsigned int var) const
  {
    return _local_to_global_dof_index[getElemLocalDofIndex(elem, i, var)];
  }

  /**
   * Get the global DOF index of a scalar variable
   * @param i The scalar DOF index
   * @param var The variable number
   * @returns The global DOF index
   */
  KOKKOS_FUNCTION dof_id_type getScalarGlobalDofIndex(unsigned int i, unsigned int var) const
  {
    return _local_to_global_dof_index[getScalarLocalDofIndex(i, var)];
  }

  /**
   * Get the global DOF index of a local DOF index
   * @param dof The local DOF index
   * @returns The global DOF index
   */
  KOKKOS_FUNCTION dof_id_type localToGlobalDofIndex(dof_id_type dof) const
  {
    return _local_to_global_dof_index[dof];
  }

  /**
   * Get a tagged Kokkos vector
   * @param tag The vector tag
   * @returns The Kokkos vector
   */
  KOKKOS_FUNCTION Vector & getVector(TagID tag) const { return _vectors[tag]; }

  /**
   * Get a tagged Kokkos matrix
   * @param tag The matrix tag
   * @returns The Kokkos matrix
   */
  KOKKOS_FUNCTION Matrix & getMatrix(TagID tag) const { return _matrices[tag]; }

  /**
   * Get the DOF value of a tagged vector
   * @param dof The local DOF index
   * @param tag The vector tag
   * @returns The DOF value
   */
  KOKKOS_FUNCTION Real & getVectorDofValue(const dof_id_type dof, const TagID tag) const
  {
    return _vectors[tag][dof];
  }

  /**
   * Get an entry from a tagged matrix
   * @param row The local row index
   * @param col The global column index
   * @param tag The matrix tag
   * @returns The entry from the tagged matrix
   */
  KOKKOS_FUNCTION Real & getMatrixValue(dof_id_type row, dof_id_type col, TagID tag) const
  {
    return _matrices[tag](row, col);
  }

  /**
   * Build the element-to-CSR map of a variable block once, so that the Jacobian writers of the
   * block skip the column search. Every matrix tag shares the sparsity, so one map serves all.
   * A block of a scalar variable gets no map, and neither does any block when a row has more
   * columns than a map entry can address.
   * @param ivar The row variable number
   * @param jvar The column variable number
   */
  void requestElemCsrMap(unsigned int ivar, unsigned int jvar);

  /**
   * Get the position of an element matrix entry within its CSR row through the element-to-CSR map
   * @param elem The contiguous element ID
   * @param i The element-local DOF index of the row variable
   * @param j The element-local DOF index of the column variable
   * @param ivar The row variable number
   * @param jvar The column variable number
   * @returns The offset from the start of the row, or -1 if the block or the element has no map
   * entry
   */
  KOKKOS_FUNCTION int getElemCsrOffset(ContiguousElementID elem,
                                       unsigned int i,
                                       unsigned int j,
                                       unsigned int ivar,
                                       unsigned int jvar) const;

#endif

protected:
  /**
   * Reference of the MOOSE system
   */
  SystemBase & _system;

  /**
   * Reference of the MOOSE mesh
   */
  const MooseMesh & _mesh;

  /**
   * Reference of the libMesh communicator
   */
  const Parallel::Communicator & _comm;

  /**
   * Reference of the libMesh DOF map
   */
  const libMesh::DofMap & _dof_map;

  /**
   * Local DOF ranges
   */
  ///@{
  const dof_id_type _first_dof;
  const dof_id_type _end_dof;
  ///@}

  /**
   * Number of variables
   */
  const unsigned int _num_vars;

  /**
   * Number of local DOFs
   */
  const dof_id_type _num_local_dofs;

  /**
   * Number of ghost DOFs
   */
  const dof_id_type _num_ghost_dofs;

  /**
   * Kokkos vectors and matrices on device
   */
  ///@{
  Array<Vector> _vectors;
  Array<Matrix> _matrices;
  ///@}

  /**
   * Local element DOF indices of each variable
   */
  Array<Array2D<dof_id_type>> _local_elem_dof_index;

  /**
   * DOF indices of each scalar variable
   */
  Array<Array<dof_id_type>> _scalar_dof_index;

  /**
   * Map from local DOF index to global DOF index
   */
  Array<dof_id_type> _local_to_global_dof_index;

  /**
   * Maximum number of DOFs per element for each variable
   */
  Array<unsigned int> _max_dofs_per_elem;

  /**
   * Whether each variable is scalar
   */
  Array<bool> _var_is_scalar;

  /**
   * Equation scaling factor of each variable
   */
  Array<Real> _var_scaling_factor;

  /**
   * Whether each variable is active on subdomains
   */
  Array2D<bool> _var_subdomain_active;

  /**
   * List of active variable numbers
   */
  Array<unsigned int> _active_variables;

  /**
   * List of active tags
   */
  ///@{
  Array<TagID> _active_solution_tags;
  Array<TagID> _active_residual_tags;
  Array<TagID> _active_matrix_tags;
  ///@}

  /**
   * Flag whether each tag is active
   */
  ///@{
  Array<bool> _residual_tag_active;
  Array<bool> _matrix_tag_active;
  ///@}

  /**
   * List of DOFs to send and receive
   */
  ///@{
  Array<Array<dof_id_type>> _local_comm_list;
  Array<Array<dof_id_type>> _ghost_comm_list;
  ///@}

private:
  /**
   * Setup variable data
   */
  void setupVariables();

  /**
   * Update variable scaling factors on device
   */
  void updateVariableScalingFactors();

  /**
   * Setup DOF data
   */
  void setupDofs();

  /**
   * Setup sparsity data
   */
  void setupSparsity();

  /**
   * Matrix sparsity pattern data
   */
  Sparsity _sparsity;

  /**
   * Largest number of columns of a sparsity row
   */
  PetscInt _max_row_columns = 0;

  /**
   * Map entry of an element matrix entry outside the sparsity, for example of an inactive variable
   */
  static constexpr uint16_t invalid_csr_offset = std::numeric_limits<uint16_t>::max();

  /**
   * Element-to-CSR map of each (row variable, column variable) block, built on request. Entry
   * (j, i, elem) holds the offset of element matrix entry (i, j) of a local element within its CSR
   * row. A row offset takes half the memory of a position in the value array, and the writer reads
   * the row start, which the Kokkos threads of a row share. The column DOF is fastest, so the
   * Kokkos threads of an element read consecutive entries.
   */
  Array2D<Array3D<uint16_t>> _elem_csr_maps;
};

#ifdef MOOSE_KOKKOS_SCOPE
KOKKOS_FUNCTION inline int
System::getElemCsrOffset(const ContiguousElementID elem,
                         const unsigned int i,
                         const unsigned int j,
                         const unsigned int ivar,
                         const unsigned int jvar) const
{
  const auto & map = _elem_csr_maps(ivar, jvar);

  if (!map.isAlloc() || elem >= map.n(2))
    return -1;

  const auto offset = map(j, i, elem);

  return offset == invalid_csr_offset ? -1 : offset;
}
#endif

#ifdef MOOSE_KOKKOS_SCOPE
#define MakeSystemHolderMethods(SystemTypeName)                                                    \
  KOKKOS_FUNCTION const Array<SystemTypeName> & kokkosSystems() const                              \
  {                                                                                                \
    KOKKOS_IF_ON_HOST(return _systems_host;)                                                       \
    return _systems_device;                                                                        \
  }                                                                                                \
  Array<SystemTypeName> & kokkosSystems() { return _systems_host; }                                \
  KOKKOS_FUNCTION const SystemTypeName & kokkosSystem(unsigned int sys) const                      \
  {                                                                                                \
    KOKKOS_IF_ON_HOST(return _systems_host[sys];)                                                  \
    return _systems_device[sys];                                                                   \
  }                                                                                                \
  SystemTypeName & kokkosSystem(unsigned int sys) { return _systems_host[sys]; }
#else
#define MakeSystemHolderMethods(SystemTypeName)
#endif

/**
 * The Kokkos interface that holds the host reference of the Kokkos systems and copies it to device
 * during parallel dispatch.
 * Maintains synchronization between host and device Kokkos systems and provides access to the
 * appropriate Kokkos systems depending on the architecture.
 */
// clang-format off
#define MakeSystemHolder(SystemTypeName)                                                           \
  class SystemTypeName##Holder                                                                     \
  {                                                                                                \
  public:                                                                                          \
    SystemTypeName##Holder(Array<SystemTypeName> & systems)                                        \
      : _systems_host(systems), _systems_device(systems)                                           \
    {                                                                                              \
    }                                                                                              \
    SystemTypeName##Holder(const SystemTypeName##Holder & holder)                                  \
      : _systems_host(holder._systems_host), _systems_device(holder._systems_host)                 \
    {                                                                                              \
    }                                                                                              \
    MakeSystemHolderMethods(SystemTypeName)                                                        \
  private:                                                                                         \
    Array<SystemTypeName> & _systems_host;                                                         \
    const Array<SystemTypeName> _systems_device;                                                   \
  }
// clang-format on

MakeSystemHolder(System);
} // namespace Moose::Kokkos
