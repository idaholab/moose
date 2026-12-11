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

#include "MFEMContainers.h"
#include "MooseTypes.h"
#include "libmesh/ignore_warnings.h"
#include "mfem.hpp"
#include "libmesh/restore_warnings.h"

#include <memory>

class MooseBase;
class InputParameters;

/**
 * Utilities for MFEM global scalar variables. Each global scalar variable is a single unknown whose
 * true DoF is owned by rank 0, while its value is replicated on all ranks.
 */
namespace Moose::MFEM
{
/// Number of true DoFs of a global scalar variable owned by this rank.
int globalScalarTrueVSize(MPI_Comm comm);

/// Copy the replicated values of the global scalar variables @p names into consecutive blocks of
/// @p true_vector, starting from block @p first_block.
void globalScalarValuesToTrueVector(const GlobalScalarVariables & global_scalar_variables,
                                    const std::vector<std::string> & names,
                                    mfem::BlockVector & true_vector,
                                    int first_block,
                                    MPI_Comm comm);

/// Set the replicated values of the global scalar variables @p names from consecutive blocks of
/// @p true_vector, starting from block @p first_block, by broadcasting the entries owned by rank 0.
void globalScalarValuesFromTrueVector(const mfem::BlockVector & true_vector,
                                      int first_block,
                                      const std::vector<std::string> & names,
                                      GlobalScalarVariables & global_scalar_variables,
                                      MPI_Comm comm);

/// Build the HypreParMatrix with a single column, owned by rank 0, whose entries are the true-DoF
/// vector @p column on @p fespace. Only the nonzero entries of @p column are stored.
std::unique_ptr<mfem::HypreParMatrix>
globalScalarColumnMatrix(const mfem::ParFiniteElementSpace & fespace, const mfem::Vector & column);

/// Build the 1x1 HypreParMatrix with entry @p value, owned by rank 0.
std::unique_ptr<mfem::HypreParMatrix> globalScalarMatrix(MPI_Comm comm, mfem::real_t value);

/// Name of whichever of the test variable 'variable' and the trial variable 'trial_variable' in
/// @p parameters of an object coupling a field variable and a global scalar variable is the field
/// variable, erroring unless exactly one of them is a global scalar variable.
const VariableName & globalScalarCouplingFieldVariableName(const InputParameters & parameters);

/// Error unless the global scalar variable named by parameter 'variable' of @p object has an
/// equation of its own, rather than being the time derivative of another global scalar variable.
void checkGlobalScalarTestVariable(const MooseBase & object,
                                   const TimeDerivativeMap & time_derivative_map);
}

#endif
