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
#include "MFEMGlobalScalarKernel.h"
#include "MFEMGlobalScalarCouplingKernel.h"
#include "MFEMGlobalScalarCouplingBC.h"

#include <map>
#include <memory>

namespace Moose::MFEM
{
/**
 * Equations of the global scalar variables of an EquationSystem, and their couplings to its field
 * variables.
 *
 * The blocks of the global scalar variables \f$s\f$ follow those of the field variables \f$u\f$,
 * bordering the system as
 * \f[
 * \begin{bmatrix} A & B \\ C & D \end{bmatrix} \begin{bmatrix} u \\ s \end{bmatrix} =
 * \begin{bmatrix} b \\ g \end{bmatrix}.
 * \f]
 * The EquationSystem forms \f$A\f$ and \f$b\f$, while this class holds the kernels and boundary
 * conditions contributing to \f$B\f$, \f$C\f$, \f$D\f$ and \f$g\f$, and forms those blocks.
 *
 * Kernels and boundary conditions whose trial variable is a time derivative contribute to the
 * column of the variable it is the derivative of, and to the right hand side through the value of
 * that variable at the previous timestep.
 */
class GlobalScalarEquations
{
public:
  /// Set the map used to recognize trial variables that are time derivatives. To be called before
  /// adding kernels and boundary conditions.
  void SetTimeDerivativeMap(const TimeDerivativeMap & time_derivative_map)
  {
    _time_derivative_map = &time_derivative_map;
  }

  /// Add kernel acting only on global scalar variables.
  void AddKernel(std::shared_ptr<MFEMGlobalScalarKernel> kernel);
  /// Add kernel coupling a field variable and a global scalar variable.
  void AddCouplingKernel(std::shared_ptr<MFEMGlobalScalarCouplingKernel> kernel);
  /// Add boundary condition coupling a field variable and a global scalar variable.
  void AddCouplingBC(std::shared_ptr<MFEMGlobalScalarCouplingBC> bc);

  /**
   * Find the global scalar variables solved for, erroring unless each both has an equation and is
   * acted on, and every field variable coupled to one is a trial variable of the system.
   * @param gridfunctions GridFunctions of the field variables
   * @param global_scalar_variables Replicated values of the problem's global scalar variables
   * @param comm Communicator over which the values are replicated
   * @param field_var_names Field trial variables of the system, in the order of their blocks
   */
  void Init(const GridFunctions & gridfunctions,
            GlobalScalarVariables & global_scalar_variables,
            MPI_Comm comm,
            const std::vector<std::string> & field_var_names);

  /// Names of the global scalar variables solved for, in the order of their blocks. Available once
  /// Init() has been called.
  const std::vector<std::string> & GetVariableNames() const { return _var_names; }

  /**
   * Assemble the contributions of all kernels and boundary conditions.
   * @param field_lfs Assembled linear forms of the field variables, to which the values of global
   * scalar variables at the previous timestep are added where their time derivatives are coupled
   * @param dt Factor scaling terms that do not involve time derivatives: the timestep in transient
   * problems, as for field variables, and one in steady ones
   */
  void Build(NamedFieldsMap<mfem::ParLinearForm> & field_lfs, mfem::real_t dt);

  /**
   * Form the blocks of the system matrix, and the parts of the solution and right hand side
   * vectors, involving global scalar variables.
   * @param ess_tdof_lists Essentially constrained true DoFs of each field variable
   * @param h_blocks Blocks of the system matrix, taking ownership of those formed
   * @param trueX Solution vector, whose field blocks hold the values of constrained true DoFs
   * @param trueRHS Right hand side vector
   */
  void FormBlocks(const std::vector<mfem::Array<int>> & ess_tdof_lists,
                  mfem::Array2D<const mfem::HypreParMatrix *> & h_blocks,
                  mfem::BlockVector & trueX,
                  mfem::BlockVector & trueRHS) const;

  /// Set the replicated values of the global scalar variables from their blocks of @p trueX.
  void SetVariablesFromTrueVector(const mfem::BlockVector & trueX) const;

private:
  /// A kernel or boundary condition contributing to the system
  template <typename T>
  struct Term
  {
    std::shared_ptr<T> object;
    /// Trial variable of the object, or the variable it is the time derivative of
    std::string trial_var_name;
    /// Whether the trial variable of the object is a time derivative
    bool is_time_derivative;
  };

  /// Linear forms coupling field and global scalar variables, labelled by test and trial variable.
  /// Each is on the space of whichever of the two is the field variable.
  using CouplingForms =
      std::map<std::pair<std::string, std::string>, std::unique_ptr<mfem::ParLinearForm>>;

  template <typename T>
  Term<T> MakeTerm(std::shared_ptr<T> object) const;

  /// Build and assemble the linear forms of the coupling kernels and boundary conditions that act
  /// on time derivatives, or of those that do not.
  CouplingForms BuildCouplingForms(bool is_time_derivative) const;

  std::vector<Term<MFEMGlobalScalarKernel>> _kernels;
  std::vector<Term<MFEMGlobalScalarCouplingKernel>> _coupling_kernels;
  std::vector<Term<MFEMGlobalScalarCouplingBC>> _coupling_bcs;

  std::vector<std::string> _var_names;
  std::vector<std::string> _field_var_names;

  /// Coefficients of global scalar variables in each other's equations, labelled by test and trial
  /// variable. Every diagonal coefficient is present, and others only where a kernel adds one.
  std::map<std::pair<std::string, std::string>, mfem::real_t> _coefficients;
  /// Right hand sides of the equations of the global scalar variables
  std::map<std::string, mfem::real_t> _rhs;
  CouplingForms _coupling_lfs;

  /// Null in steady problems, where no variable is a time derivative
  const TimeDerivativeMap * _time_derivative_map = nullptr;
  const GridFunctions * _gridfunctions = nullptr;
  GlobalScalarVariables * _global_scalar_variables = nullptr;
  MPI_Comm _comm = MPI_COMM_NULL;
};

} // namespace Moose::MFEM

#endif
