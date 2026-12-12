//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#pragma once

#include "libmesh/ignore_warnings.h"
#include "mfem.hpp"
#include "libmesh/restore_warnings.h"
#include "MFEMContainers.h"

namespace Moose::MFEM
{
/**
 * Values of the global scalar variables of a problem, each a vector of size one that is replicated
 * on every rank of a communicator.
 *
 * Each global scalar variable is a single unknown, and so has one true DoF, which is owned by
 * rank 0.
 */
class GlobalScalarVariables : public NamedFieldsMap<mfem::Vector>
{
public:
  /// Set the communicator over which the values are replicated.
  void SetComm(MPI_Comm comm) { _comm = comm; }

  /// Returns the communicator over which the values are replicated.
  [[nodiscard]] MPI_Comm GetComm() const;

  /// Returns the number of true DoFs of each global scalar variable that are owned by this rank.
  [[nodiscard]] int TrueVSize() const;

  /// Returns the partitioning of the true DoF of each global scalar variable, in the format used by
  /// hypre, as mfem::ParFiniteElementSpace::GetTrueDofOffsets() does for a field variable.
  [[nodiscard]] std::vector<HYPRE_BigInt> GetTrueDofOffsets() const;

  /// Copy the values of the global scalar variables @p names into consecutive blocks of
  /// @p true_vector, starting from block @p first_block.
  void GetTrueDofs(const std::vector<std::string> & names,
                   mfem::BlockVector & true_vector,
                   int first_block) const;

  /// Set the values of the global scalar variables @p names from consecutive blocks of
  /// @p true_vector, starting from block @p first_block, on all ranks.
  void SetFromTrueDofs(const std::vector<std::string> & names,
                       const mfem::BlockVector & true_vector,
                       int first_block);

private:
  MPI_Comm _comm = MPI_COMM_NULL;
};

} // namespace Moose::MFEM

#endif
