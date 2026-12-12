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
#include "GlobalScalarVariables.h"

#include <map>
#include <memory>

class MFEMGlobalScalarCoupling;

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
 * The EquationSystem forms \f$A\f$ and \f$b\f$, while this class holds the kernels and couplings
 * contributing to \f$B\f$, \f$C\f$, \f$D\f$ and \f$g\f$, and forms those blocks.
 *
 * Kernels and couplings whose trial variable is a time derivative contribute to the column of the
 * variable it is the derivative of, and to the right hand side through the value of that variable
 * at the previous timestep.
 */
class GlobalScalarEquations
{
public:
  /// Set the map used to recognize trial variables that are time derivatives. To be called before
  /// adding kernels and couplings.
  void SetTimeDerivativeMap(const TimeDerivativeMap & time_derivative_map)
  {
    _time_derivative_map = &time_derivative_map;
  }

  /// Add kernel acting only on global scalar variables.
  void AddKernel(std::shared_ptr<MFEMGlobalScalarKernel> kernel);
  /// Add kernel or boundary condition coupling a field variable and a global scalar variable,
  /// erroring if it does not hold the linear form that couples them.
  /// @returns Name of the field variable, or of the variable it is the time derivative of
  std::string AddCoupling(std::shared_ptr<MFEMGlobalScalarCoupling> coupling);

  /**
   * Find the global scalar variables solved for, erroring unless each both has an equation and is
   * acted on, and every field variable coupled to one is a trial variable of the system.
   * @param gridfunctions GridFunctions of the field variables
   * @param global_scalar_variables Replicated values of the problem's global scalar variables
   * @param field_var_names Field trial variables of the system, in the order of their blocks
   */
  void Init(const GridFunctions & gridfunctions,
            GlobalScalarVariables & global_scalar_variables,
            const std::vector<std::string> & field_var_names);

  /// Names of the global scalar variables solved for, in the order of their blocks. Available once
  /// Init() has been called.
  const std::vector<std::string> & GetGlobalScalarVarNames() const
  {
    return _global_scalar_var_names;
  }

  /**
   * Assemble the contributions of all kernels and couplings.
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
  /// A kernel acting only on global scalar variables
  struct KernelTerm
  {
    std::shared_ptr<MFEMGlobalScalarKernel> kernel;
    /// Trial variable of the kernel, or the variable it is the time derivative of
    std::string trial_var_name;
    /// Whether the trial variable of the kernel is a time derivative
    bool is_time_derivative;
  };

  /// A kernel or boundary condition coupling a field variable and a global scalar variable
  struct CouplingTerm
  {
    std::shared_ptr<MFEMGlobalScalarCoupling> coupling;
    /// Field variable of the coupling, or the variable it is the time derivative of
    std::string field_var_name;
    /// Global scalar variable of the coupling, or the variable it is the time derivative of
    std::string global_scalar_var_name;
    /// Whether the trial variable of the coupling is a time derivative
    bool is_time_derivative;
  };

  /// True-DoF vectors of assembled linear forms on the spaces of field variables, labelled by
  /// global scalar variable and field variable
  using CouplingVectors = std::map<std::pair<std::string, std::string>, mfem::Vector>;

  /// If @p trial_var_name is a time derivative, replace it with the name of the variable it is the
  /// time derivative of.
  /// @returns Whether it was a time derivative
  bool ReplaceTimeDerivative(std::string & trial_var_name) const;

  std::vector<KernelTerm> _kernels;
  std::vector<CouplingTerm> _couplings;

  std::vector<std::string> _global_scalar_var_names;
  std::vector<std::string> _field_var_names;

  /// Coefficients of global scalar variables in each other's equations, labelled by test and trial
  /// variable. Every diagonal coefficient is present, and others only where a kernel adds one.
  std::map<std::pair<std::string, std::string>, mfem::real_t> _coefficients;
  /// Right hand sides of the equations of the global scalar variables
  std::map<std::string, mfem::real_t> _rhs;
  /// Rows of \f$C\f$: field variables in the equations of global scalar variables
  CouplingVectors _rows;
  /// Columns of \f$B\f$: global scalar variables in the equations of field variables
  CouplingVectors _columns;

  /// Null in steady problems, where no variable is a time derivative
  const TimeDerivativeMap * _time_derivative_map = nullptr;
  const GridFunctions * _gridfunctions = nullptr;
  GlobalScalarVariables * _global_scalar_variables = nullptr;
};

} // namespace Moose::MFEM

#endif
