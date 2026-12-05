//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMScalarVariableUtils.h"

namespace Moose::MFEM
{

int
scalarTrueVSize(MPI_Comm comm)
{
  int rank;
  MPI_Comm_rank(comm, &rank);
  return rank == 0 ? 1 : 0;
}

void
scalarValueToTrueVector(const mfem::Vector & value, mfem::Vector & true_block, MPI_Comm comm)
{
  if (scalarTrueVSize(comm))
    true_block.HostWrite()[0] = value.HostRead()[0];
}

void
scalarValueFromTrueVector(const mfem::Vector & true_block, mfem::Vector & value, MPI_Comm comm)
{
  auto * const value_data = value.HostReadWrite();
  if (scalarTrueVSize(comm))
    value_data[0] = true_block.HostRead()[0];
  MPI_Bcast(value_data, 1, mfem::MPITypeMap<mfem::real_t>::mpi_type, 0, comm);
}

}

#endif
