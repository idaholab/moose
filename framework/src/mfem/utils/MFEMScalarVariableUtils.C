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
#include "MooseBase.h"
#include "MFEMProblem.h"
#include "libmesh/int_range.h"
using libMesh::index_range;
using libMesh::make_range;

namespace
{
/// Partitioning, in the format hypre is configured to use, of a single row or column of a
/// HypreParMatrix owned by rank 0
std::vector<HYPRE_BigInt>
scalarPartitioning(MPI_Comm comm)
{
  int rank, num_procs;
  MPI_Comm_rank(comm, &rank);
  MPI_Comm_size(comm, &num_procs);
  if (HYPRE_AssumedPartitionCheck())
    return {rank == 0 ? 0 : 1, 1};
  std::vector<HYPRE_BigInt> partitioning(num_procs + 1, 1);
  partitioning[0] = 0;
  return partitioning;
}
}

namespace Moose::MFEM
{

int
scalarTrueVSize(MPI_Comm comm)
{
  mooseAssert(comm != MPI_COMM_NULL,
              "MFEM scalar variables require the communicator they are replicated over, which an "
              "EquationSystem receives from SetScalarVariables().");
  int rank;
  MPI_Comm_rank(comm, &rank);
  return rank == 0 ? 1 : 0;
}

void
scalarValuesToTrueVector(const ScalarVariables & scalar_variables,
                         const std::vector<std::string> & names,
                         mfem::BlockVector & true_vector,
                         int first_block,
                         MPI_Comm comm)
{
  for (const auto i : index_range(names))
    if (scalarTrueVSize(comm))
      true_vector.GetBlock(first_block + i).HostWrite()[0] =
          scalar_variables.GetRef(names[i]).HostRead()[0];
}

void
scalarValuesFromTrueVector(const mfem::BlockVector & true_vector,
                           int first_block,
                           const std::vector<std::string> & names,
                           ScalarVariables & scalar_variables,
                           MPI_Comm comm)
{
  for (const auto i : index_range(names))
  {
    const auto & true_block = true_vector.GetBlock(first_block + i);
    true_block.SyncMemory(true_vector);
    auto * const value_data = scalar_variables.GetRef(names[i]).HostReadWrite();
    if (scalarTrueVSize(comm))
      value_data[0] = true_block.HostRead()[0];
    MPI_Bcast(value_data, 1, mfem::MPITypeMap<mfem::real_t>::mpi_type, 0, comm);
  }
}

std::unique_ptr<mfem::HypreParMatrix>
scalarColumnMatrix(const mfem::ParFiniteElementSpace & fespace, const mfem::Vector & column)
{
  const auto * const column_data = column.HostRead();
  std::vector<int> I(column.Size() + 1, 0);
  std::vector<HYPRE_BigInt> J;
  std::vector<mfem::real_t> data;
  for (const auto i : make_range(column.Size()))
  {
    if (column_data[i] != 0.0)
    {
      J.push_back(0);
      data.push_back(column_data[i]);
    }
    I[i + 1] = J.size();
  }
  const auto partitioning = scalarPartitioning(fespace.GetComm());
  return std::make_unique<mfem::HypreParMatrix>(fespace.GetComm(),
                                                column.Size(),
                                                fespace.GlobalTrueVSize(),
                                                1,
                                                I.data(),
                                                J.data(),
                                                data.data(),
                                                fespace.GetTrueDofOffsets(),
                                                partitioning.data());
}

std::unique_ptr<mfem::HypreParMatrix>
scalarScalarMatrix(MPI_Comm comm, mfem::real_t value)
{
  const auto num_rows = scalarTrueVSize(comm);
  const int I[2] = {0, num_rows};
  const HYPRE_BigInt J[1] = {0};
  const auto partitioning = scalarPartitioning(comm);
  return std::make_unique<mfem::HypreParMatrix>(
      comm, num_rows, 1, 1, I, J, &value, partitioning.data(), partitioning.data());
}

const VariableName &
scalarCouplingFieldVariableName(const InputParameters & parameters)
{
  const auto & problem = cast_ref<const MFEMProblem &>(
      *parameters.getCheckedPointerParam<SubProblem *>("_subproblem"));
  const auto & scalar_variables = problem.getProblemData().scalar_variables;
  const auto & test_var_name = parameters.get<VariableName>("variable");
  const auto & trial_var_name = parameters.get<VariableName>("trial_variable");
  const bool scalar_test = scalar_variables.Has(test_var_name);
  if (scalar_test == scalar_variables.Has(trial_var_name))
    parameters.paramError("trial_variable",
                          "Exactly one of 'variable' and 'trial_variable' must be an MFEM scalar "
                          "variable.");
  return scalar_test ? trial_var_name : test_var_name;
}

void
checkScalarTestVariable(const MooseBase & object, const TimeDerivativeMap & time_derivative_map)
{
  const auto & var_name = object.getParam<VariableName>("variable");
  if (time_derivative_map.isTimeDerivative(var_name))
    object.paramError("variable",
                      "'",
                      var_name,
                      "' is the time derivative of a scalar variable, so has no equation of its "
                      "own.");
}
}

#endif
