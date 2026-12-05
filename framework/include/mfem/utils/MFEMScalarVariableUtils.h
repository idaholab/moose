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

#include <memory>

/**
 * Utilities for the true-DoF representation of MFEM scalar variables. Each scalar variable is a
 * single global unknown whose true DoF is owned by rank 0, while its value is replicated on all
 * ranks.
 */
namespace Moose::MFEM
{
/// Number of true DoFs of a scalar variable owned by this rank.
int scalarTrueVSize(MPI_Comm comm);

/// Copy the replicated value of a scalar variable into its true-DoF block.
void scalarValueToTrueVector(const mfem::Vector & value, mfem::Vector & true_block, MPI_Comm comm);

/// Set the replicated value of a scalar variable from its true-DoF block by broadcasting the
/// entry owned by rank 0.
void
scalarValueFromTrueVector(const mfem::Vector & true_block, mfem::Vector & value, MPI_Comm comm);

/// Build the HypreParMatrix with a single column, owned by rank 0, whose entries are the true-DoF
/// vector @p column on @p fespace. Only the nonzero entries of @p column are stored.
std::unique_ptr<mfem::HypreParMatrix>
scalarColumnMatrix(const mfem::ParFiniteElementSpace & fespace, const mfem::Vector & column);

/// Build the 1x1 HypreParMatrix with entry @p value, owned by rank 0.
std::unique_ptr<mfem::HypreParMatrix> scalarScalarMatrix(MPI_Comm comm, mfem::real_t value);
}

#endif
