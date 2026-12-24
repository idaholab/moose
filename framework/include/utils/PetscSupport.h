//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "libmesh/libmesh.h"

// MOOSE includes
#include "SolverParams.h"
#include "MultiMooseEnum.h"

#include "libmesh/petsc_macro.h"
#include "libmesh/linear_solver.h"
#include "libmesh/petsc_linear_solver.h"

#include <petscksp.h>

// Forward declarations
class FEProblemBase;
class NonlinearSystemBase;
class CommandLine;
class InputParameters;
class ParallelParamObject;
class MooseBase;
class SolverSystem;

namespace libMesh
{
class EquationSystems;
class DofMapBase;
}

namespace Moose
{
namespace PetscSupport
{

/**
 * A struct for storing the various types of petsc options and values
 */
class PetscOptions
{
public:
  PetscOptions()
    : flags("", "", true), dont_add_these_options("", "", true), user_set_options("", "", true)
  {
  }

  /// PETSc key-value pairs
  std::vector<std::pair<std::string, std::string>> pairs;

  /// Single value PETSc options (flags)
  MultiMooseEnum flags;

  /// Flags to explicitly not set, even if they are specified programmatically
  MultiMooseEnum dont_add_these_options;

  /// Options that are set by the user at the input level
  MultiMooseEnum user_set_options;

  /// Preconditioner description
  std::string pc_description;
};

/**
 * Activates a problem's PETSc options database for the lifetime of this scope.
 */
class PetscOptionsScope
{
public:
  explicit PetscOptionsScope(FEProblemBase & problem);
  ~PetscOptionsScope();

  PetscOptionsScope(const PetscOptionsScope &) = delete;
  PetscOptionsScope & operator=(const PetscOptionsScope &) = delete;

private:
  /// Problem whose PETSc options database is activated
  FEProblemBase & _problem;

  /// Whether a database was pushed and therefore needs to be popped
  bool _pushed;
};

/**
 * A function for setting the PETSc options in PETSc from the options supplied to MOOSE. This
 * interface function should be used when setting options on a per-system basis
 */
void petscSetOptions(const PetscOptions & po,
                     const SolverParams & solver_params,
                     FEProblemBase * const problem = nullptr);

/**
 * A function for setting the PETSc options in PETSc from the options supplied to MOOSE. This
 * interface function should be used for setting options all at once for all systems in a
 * multi-system context. Note that PetscOptions is not a vector because the options database has
 * prefixes for the different systems
 */
void petscSetOptions(const PetscOptions & po,
                     const std::vector<SolverParams> & solver_params,
                     FEProblemBase * problem);

/**
 * A function for setting in PETSc the options of a solver outside MOOSE's libMesh systems, such as
 * the one of an ExternalProblem. It inserts only the options the user supplied to MOOSE, in the
 * input file or on the command line. Unlike petscSetOptions, it omits the options MOOSE derives
 * for its own solves (solve type, line search, converged-reason flags, preconditioner defaults),
 * keeps the options already in the database, such as those of PETSC_OPTIONS, and does not apply
 * vector or matrix types to the libMesh systems. MOOSE solves must use petscSetOptions instead.
 */
void petscSetExternalSolverOptions(const PetscOptions & po, const FEProblemBase & problem);

/**
 * Set the default options for a KSP
 */
void
petscSetKSPDefaults(const FEProblemBase & problem, const SolverSystem & solver_system, KSP ksp);

/**
 * Set the defaults for a libMesh LinearSolver
 *
 * Used in explicit solves
 */
template <typename T>
void
setLinearSolverDefaults(const FEProblemBase & problem,
                        const SolverSystem & solver_system,
                        libMesh::LinearSolver<T> & linear_solver)
{
  petscSetKSPDefaults(problem,
                      solver_system,
                      libMesh::cast_ref<libMesh::PetscLinearSolver<T> &>(linear_solver).ksp());
}

/**
 * Sets the default options for PETSc
 */
void petscSetDefaults(FEProblemBase & problem);

PetscErrorCode petscSetupOutput(CommandLine * cmd_line);

/**
 * Helper function for outputting the norm values with/without color
 */
void outputNorm(libMesh::Real old_norm, libMesh::Real norm, bool use_color = false);

/**
 * Helper function for displaying the linear residual during PETSC solve
 */
PetscErrorCode petscLinearMonitor(KSP /*ksp*/, PetscInt its, PetscReal rnorm, void * void_ptr);

/**
 * Process the MOOSE-wrapped nonlinear solver options of \p params for every nonlinear system.
 * These options are solve_type, line_search, and mffd_type.
 */
void processSingletonMooseWrappedNonlinearOptions(FEProblemBase & fe_problem,
                                                  const InputParameters & params);

/**
 * Process the MOOSE-wrapped PETSc options of \p params for \p solver_system only. These options
 * are solve_type, line_search, and mffd_type. They configure a Newton-Krylov solve, so this
 * function does nothing for a linear system. In an EigenProblem, solve_type holds an eigenvalue
 * solve type, for example KRYLOVSCHUR. EigenProblemSolve stores that value itself, so this function
 * ignores solve_type when \p fe_problem is an \p EigenProblem.
 */
void processSingletonMooseWrappedNonlinearOptions(FEProblemBase & fe_problem,
                                                  const InputParameters & params,
                                                  const SolverSystem & solver_system);

/**
 * Stores the PETSc options supplied from the parameter object on the problem
 * @param fe_problem The problem on which we will store the parameters
 * @param prefix A prefix to apply to all the parameter object's PETSc options. This should either
 * be a single character '-' or a string like "-foo_" where the trailing '_' is required
 * @param param_object The parameter object potentially holding PETSc options
 * String prefixes may be used to select the system the parameters is applied to
 */
void storePetscOptions(FEProblemBase & fe_problem,
                       const std::string & prefix,
                       const ParallelParamObject & param_object);

/**
 * Stores the PETSc options supplied from the parameter object on the problem for one solver
 * system. The options get the prefix of \p solver_system, and the MOOSE-wrapped options apply to
 * \p solver_system only.
 */
void storePetscOptions(FEProblemBase & fe_problem,
                       const SolverSystem & solver_system,
                       const ParallelParamObject & param_object);

/**
 * Set flags that will instruct the user on the reason their simulation diverged from PETSc's
 * perspective
 * @param fe_problem The problem from which to retrieve the PETSc options
 * @param prefix The prefix to add to the convergence flags. This should not contain a
 * leading dash per PETSc prefix convention. Note that this function will immediately \emph add said
 * dash at the start of \p prefix so that calls to \p PetscOptionsSetValue work. This is the
 * reason we pass \p prefix by value
 */
void setConvergedReasonFlags(FEProblemBase & fe_problem, std::string prefix);

/**
 * Sets the FE problem's solve type from the input params.
 */
void setSolveTypeFromParams(FEProblemBase & fe_problem, const InputParameters & params);

/**
 * Sets the FE problem's line search from the input params.
 */
void setLineSearchFromParams(FEProblemBase & fe_problem, const InputParameters & params);

/**
 *  Sets the FE problem's matrix-free finite difference type from the input params.
 */
void setMFFDTypeFromParams(FEProblemBase & fe_problem, const InputParameters & params);

/**
 * Stores the Petsc flags and pair options fron the input params in the given PetscOptions object.
 */
void storePetscOptionsFromParams(FEProblemBase & fe_problem, const InputParameters & params);

/**
 * Populate flags in a given PetscOptions object using a vector of input arguments
 * @param petsc_flags Container holding the flags of the petsc options
 * @param prefix The prefix to add to the user provided \p petsc_flags. This should not contain a
 * leading dash per PETSc prefix convention. Note that this function will immediately \emph add said
 * dash at the start of \p prefix so that later calls to \p PetscOptionsSetValue work. This is the
 * reason we pass \p prefix by value
 * @param param_object The \p ParallelParamObject adding the PETSc options
 * @param petsc_options Data structure which handles petsc options within moose
 */
void addPetscFlagsToPetscOptions(const MultiMooseEnum & petsc_flags,
                                 std::string prefix,
                                 const ParallelParamObject & param_object,
                                 PetscOptions & petsc_options);

/**
 * Populate name and value pairs in a given PetscOptions object using vectors of input arguments
 * @param petsc_pair_options Option-value pairs of petsc settings
 * @param mesh_dimension The mesh dimension, needed for multigrid settings
 * @param prefix The prefix to add to the user provided \p petsc_pair_options. This should not
 * contain a leading dash per PETSc prefix convention. Note that this function will immediately
 * \emph add said dash at the start of \p prefix so that later calls to \p PetscOptionsSetValue
 * work. This is the reason we pass \p prefix by value
 * @param param_object The \p ParallelParamObject adding the PETSc options
 * @param petsc_options Data structure which handles petsc options within moose
 */
void addPetscPairsToPetscOptions(
    const std::vector<std::pair<MooseEnumItem, std::string>> & petsc_pair_options,
    const unsigned int mesh_dimension,
    std::string prefix,
    const ParallelParamObject & param_object,
    PetscOptions & petsc_options);

/**
 * Returns the valid petsc line search options as a set of strings
 */
std::set<std::string> getPetscValidLineSearches();

/**
 * @returns The parameters for PETSc flags and name/value pairs
 */
InputParameters flagAndPairOptions();

/**
 * @returns The parameters that select how a Newton solve forms its Jacobian: solve_type and
 * mffd_type
 */
InputParameters newtonJacobianParams();

/**
 * @returns The line search parameter of a nonlinear solve, line_search, with the PETSc line
 * searches
 */
InputParameters lineSearchParams();

/**
 * @returns The tolerance and iteration limit parameters of a linear (Krylov) solve
 */
InputParameters kspRelatedParams();

/**
 * @returns The PETSc parameters of a nonlinear solve: the parameters of flagAndPairOptions,
 * newtonJacobianParams, lineSearchParams, and kspRelatedParams
 */
InputParameters getPetscValidParams();

/// A helper function to produce a MultiMooseEnum with commonly used PETSc single options (flags)
MultiMooseEnum getCommonPetscFlags();

/// A helper function to produce a MultiMooseEnum with commonly used PETSc snes single options (flags)
MultiMooseEnum getCommonSNESFlags();

/// A helper function to produce a MultiMooseEnum with commonly used PETSc ksp single options (flags)
MultiMooseEnum getCommonKSPFlags();

/// A helper function to produce a MultiMooseEnum with commonly used PETSc iname options (keys in key-value pairs)
MultiMooseEnum getCommonPetscKeys();

/// A helper function to produce a MultiMooseEnum with commonly used PETSc snes option names (keys)
MultiMooseEnum getCommonSNESKeys();

/// A helper function to produce a MultiMooseEnum with commonly used PETSc ksp option names (keys)
MultiMooseEnum getCommonKSPKeys();

/// check if SNES type is variational inequalities (VI) solver
bool isSNESVI(FEProblemBase & fe_problem);

/**
 * A wrapper function for dealing with different versions of
 * PetscOptionsSetValue.  This is not generally called from
 * MOOSE code, it is instead intended to be called by stuff in
 * MOOSE::PetscSupport.
 */
void setSinglePetscOption(const std::string & name,
                          const std::string & value = "",
                          FEProblemBase * const problem = nullptr);

/**
 * Same as setSinglePetscOption, but does not set the option if it doesn't make sense for the
 * current simulation type, e.g. if \p name is contained within \p dont_add_these_options
 */
void setSinglePetscOptionIfAppropriate(const MultiMooseEnum & dont_add_these_options,
                                       const std::string & name,
                                       const std::string & value = "",
                                       FEProblemBase * const problem = nullptr);

/**
 * Register a BibTeX entry with PETSc's citation list so that it is printed (alongside the
 * run-specific citations from any PETSc solvers/preconditioners used) when the PETSc -citations
 * option is enabled. The list is printed at PetscFinalize.
 */
void registerPetscCitation(const std::string & bibtex);

/**
 * Insert command-line PETSc options into the active PETSc options database.
 *
 * When \p problem is provided, this also reapplies vector and matrix type options that may have
 * been consumed before the options database was rebuilt, which preserves PETSc's used-option
 * bookkeeping for command-line '-vec_type' and '*mat_type' options.
 */
void addPetscOptionsFromCommandline(FEProblemBase * const problem = nullptr);

/**
 * Setup which side we want to apply preconditioner
 */
void
petscSetDefaultPCSide(const FEProblemBase & problem, const SolverSystem & solver_system, KSP ksp);

/**
 * Set norm type
 */
void petscSetDefaultKSPNormType(const FEProblemBase & problem,
                                const SolverSystem & solver_system,
                                KSP ksp);

/**
 * This method takes an adjacency matrix, and a desired number of colors and applies
 * a graph coloring algorithm to produce a coloring. The coloring is returned as a vector
 * of unsigned integers indicating which color or group each vextex in the adjacency matrix
 * belongs to.
 */
void colorAdjacencyMatrix(PetscScalar * adjacency_matrix,
                          unsigned int size,
                          unsigned int colors,
                          std::vector<unsigned int> & vertex_colors,
                          const char * coloring_algorithm);

/**
 * Function to ensure that a particular petsc option is not added to the PetscOptions
 * storage object to be later set unless explicitly specified in input or on the command line.
 */
void dontAddPetscFlag(const std::string & flag, PetscOptions & petsc_options);

/**
 * Function to ensure that -snes_converged_reason is not added to the PetscOptions storage
 * object to be later set unless explicitly specified in input or on the command line.
 */
void dontAddNonlinearConvergedReason(FEProblemBase & fe_problem);

/**
 * Function to ensure that -ksp_converged_reason is not added to the PetscOptions storage
 * object to be later set unless explicitly specified in input or on the command line.
 */
void dontAddLinearConvergedReason(FEProblemBase & fe_problem);

/**
 * Function to ensure that common KSP options are not added to the PetscOptions storage
 * object to be later set unless explicitly specified in input or on the command line.
 */
void dontAddCommonKSPOptions(FEProblemBase & fe_problem);

/**
 * Function to ensure that common SNES options are not added to the PetscOptions storage
 * object to be later set unless explicitly specified in input or on the command line.
 */
void dontAddCommonSNESOptions(FEProblemBase & fe_problem);

/**
 * Prefixed variant: suppress common SNES options for the system identified by \p prefix
 * (e.g. "v_sys_"). Adds the prefixed flag/key names to the blocklist so that setSolverOptions
 * and setConvergedReasonFlags skip them for that system.
 */
void dontAddCommonSNESOptions(FEProblemBase & fe_problem, const std::string & prefix);

/**
 * Create a matrix from a binary file. Note that the returned libMesh matrix wrapper will not
 * destroy the created matrix on destruction. \p petsc_mat must be destroyed manually via \p
 * MatDestroy
 * @param mat_number_to_load A binary file may contain multiple writes of a matrix. This parameter
 * can be used to load a particular matrix from the binary file. By default we load the
 * first written matrix
 */
std::unique_ptr<PetscMatrix<Number>>
createMatrixFromFile(const libMesh::Parallel::Communicator & comm,
                     Mat & petsc_mat,
                     const std::string & binary_mat_file,
                     unsigned int mat_number_to_load = 1);

/**
 * Sets the linear solve tolerances and iteration limit in \p es from the kspRelatedParams()
 * parameters of \p solver_object
 */
void setESLinearSolverParams(libMesh::EquationSystems & es, const MooseBase & solver_object);

#define SNESGETLINESEARCH SNESGetLineSearch
}
}
