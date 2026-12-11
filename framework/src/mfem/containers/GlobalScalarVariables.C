//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "GlobalScalarVariables.h"
#include "libmesh/int_range.h"

namespace Moose::MFEM
{

MPI_Comm
GlobalScalarVariables::GetComm() const
{
  mooseAssert(_comm != MPI_COMM_NULL,
              "The communicator of the MFEM global scalar variables has not been set.");
  return _comm;
}

int
GlobalScalarVariables::TrueVSize() const
{
  int rank;
  MPI_Comm_rank(GetComm(), &rank);
  return rank == 0 ? 1 : 0;
}

std::vector<HYPRE_BigInt>
GlobalScalarVariables::GetTrueDofOffsets() const
{
  // With an assumed partition, each rank stores only the start and end of its own range
  if (HYPRE_AssumedPartitionCheck())
    return {TrueVSize() ? 0 : 1, 1};
  int num_procs;
  MPI_Comm_size(GetComm(), &num_procs);
  std::vector<HYPRE_BigInt> offsets(num_procs + 1, 1);
  offsets[0] = 0;
  return offsets;
}

void
GlobalScalarVariables::GetTrueDofs(const std::vector<std::string> & names,
                                   mfem::BlockVector & true_vector,
                                   int first_block) const
{
  for (const auto i : libMesh::index_range(names))
    if (TrueVSize())
      true_vector.GetBlock(first_block + i).HostWrite()[0] = GetRef(names[i]).HostRead()[0];
}

void
GlobalScalarVariables::SetFromTrueDofs(const std::vector<std::string> & names,
                                       const mfem::BlockVector & true_vector,
                                       int first_block)
{
  for (const auto i : libMesh::index_range(names))
  {
    const auto & true_block = true_vector.GetBlock(first_block + i);
    true_block.SyncMemory(true_vector);
    auto * const value_data = GetRef(names[i]).HostReadWrite();
    if (TrueVSize())
      value_data[0] = true_block.HostRead()[0];
    MPI_Bcast(value_data, 1, mfem::MPITypeMap<mfem::real_t>::mpi_type, 0, GetComm());
  }
}

} // namespace Moose::MFEM

#endif
