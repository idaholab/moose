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
#include "mfem/miniapps/common/pfem_extras.hpp"
#include "libmesh/restore_warnings.h"
#include "MFEMIntegratedBC.h"
#include "MFEMEssentialBC.h"
#include "MFEMEssentialConstraint.h"
#include "MFEMContainers.h"
#include "MFEMKernel.h"
#include "MFEMMixedBilinearFormKernel.h"
#include "MFEMGlobalScalarKernel.h"
#include "MFEMGlobalScalarCouplingKernel.h"
#include "MFEMGlobalScalarCouplingBC.h"
#include "ScaleIntegrator.h"
#include "NLScaleIntegrator.h"

#include <set>

namespace Moose::MFEM
{
class CoefficientManager;

/**
 * Owns the weak-form mathematics of a MOOSE MFEM problem.
 *
 * An EquationSystem stores weak-form components (bilinear, linear, mixed-bilinear,
 * and nonlinear forms) contributed by kernels and boundary conditions.  It forms the
 * constrained linear part, keeps nonlinear action forms for residual/Jacobian
 * evaluation, and exposes the solve interface as an mfem::Operator.  It is responsible
 * for applying essential-DoF constraints and propagating either itself or the assembled
 * linear operator (and bilinear form, for LOR) to the configured solver tree.
 *
 * EquationSystem is *not* responsible for grid-function bookkeeping, time stepping, or
 * solver selection - those belong to the ProblemOperator layer.
 *
 * @see ProblemOperatorBase for the conceptual split between the two layers.
 */
class EquationSystem : public mfem::Operator
{

public:
  EquationSystem() = default;
  ~EquationSystem() override;

  /// Add kernels.
  virtual void AddKernel(std::shared_ptr<MFEMKernel> kernel);
  virtual void AddIntegratedBC(std::shared_ptr<MFEMIntegratedBC> kernel);
  /// Add BC associated with essentially constrained DoFs on boundaries.
  virtual void AddEssentialBC(std::shared_ptr<MFEMEssentialBC> bc);
  /// Add constraint associated with essentially constrained DoFs on domains.
  virtual void AddEssentialConstraint(std::shared_ptr<MFEMEssentialConstraint> constraint);
  /// Add kernel acting only on global scalar variables.
  virtual void AddGlobalScalarKernel(std::shared_ptr<MFEMGlobalScalarKernel> kernel);
  /// Add kernel coupling a field variable and a global scalar variable.
  virtual void
  AddGlobalScalarCouplingKernel(std::shared_ptr<MFEMGlobalScalarCouplingKernel> kernel);
  /// Add boundary condition coupling a field variable and a global scalar variable.
  virtual void AddGlobalScalarCouplingBC(std::shared_ptr<MFEMGlobalScalarCouplingBC> bc);

  /// Set the replicated values of the problem's global scalar variables, which this system reads
  /// when assembling and sets after a solve, and the communicator over which they are replicated.
  void SetGlobalScalarVariables(GlobalScalarVariables & global_scalar_variables, MPI_Comm comm);

  /// Initialise
  virtual void Init(GridFunctions & gridfunctions,
                    ComplexGridFunctions & cmplx_gridfunctions,
                    mfem::AssemblyLevel assembly_level);
  /**
   * Build all weak-form components via BuildEquationSystem(), form the constrained linear part of
   * the system, and populate the true-DoF vectors used by the solve.
   *
   * For nonlinear problems, nonlinear forms are registered here but are not folded into the
   * assembled linear operator. Their residual action is evaluated by Mult(), and any Jacobian
   * contribution is formed at the current nonlinear iterate by GetGradient().
   *
   * This is the single public entry point for callers that want the equation system prepared for a
   * solve. Subclasses customize the form-building step by overriding BuildEquationSystem().
   */
  void FormSystem(mfem::BlockVector & trueX, mfem::BlockVector & trueRHS);
  /// Compute residual y = Mu
  void Mult(const mfem::Vector & u, mfem::Vector & residual) const override;
  /// Compute the contribution to the residual from nonlinear forms only.
  virtual void ComputeNonlinearResidual(const mfem::Vector & u, mfem::Vector & residual) const;
  /// Get Jacobian at the provided vector of true DoFs of trial variables
  mfem::Operator & GetGradient(const mfem::Vector & u) const override;
  /// Get operator handle for linear component of system operator
  mfem::OperatorHandle & GetLinearOperator() const { return _linear_operator; };

  /// Update variable from solution vector after solve
  virtual void SetTrialVariablesFromTrueVectors(const mfem::BlockVector & trueX) const;

  /// Set whether an external object (such as a nonlinear solver) requires Jacobian information for this EquationSystem.
  void SetGradientRequired(bool requires_gradient) { _gradient_required = requires_gradient; }

  /// Set the coefficient manager to notify when trial variables are updated, so that stored
  /// projections of solution-dependent coefficients are invalidated.
  void SetCoefficientManager(CoefficientManager & coefficients)
  {
    _coefficient_manager = &coefficients;
  }

  // Test variables are associated with linear forms,
  // whereas trial variables are associated with gridfunctions.
  const std::vector<std::string> & GetTrialVarNames() const { return _trial_var_names; }
  const std::vector<std::string> & GetTestVarNames() const { return _test_var_names; }
  /// Global scalar variables solved for, each acting as both a test and a trial variable. Their
  /// blocks follow those of the field variables.
  const std::vector<std::string> & GetGlobalScalarVarNames() const
  {
    return _global_scalar_var_names;
  }
  /// @returns Whether kernels added to this EquationSystem involve global scalar variables, as test
  /// or trial variables
  bool HasGlobalScalarVariables() const;

  /// Getter for block true offsets associated with the EquationSystem operator
  const mfem::Array<int> & GetBlockOffsets() const { return _block_true_offsets; }

  /**
   * @returns a reference to the MFEM ParBilinearForm corresponding to test_var_name
   */
  mfem::ParBilinearForm & GetBilinearForm(const std::string & test_var_name)
  {
    return _blfs.GetRef(test_var_name);
  }

  /**
   * @returns a reference to the MFEM ParGridFunction corresponding to trial_var_name
   */
  mfem::ParGridFunction & GetGridFunction(const std::string & trial_var_name)
  {
    return _gfuncs->GetRef(trial_var_name);
  }

  /// The true-DoF vector used for the most recent Jacobian linearization.
  const mfem::Vector & GetLinearizationPoint() const;

  /**
   * Build a fresh ParBilinearForm on the given FESpace using the same kernels as the main
   * system's bilinear form for var_name. Caller owns the returned form.
   */
  std::shared_ptr<mfem::ParBilinearForm>
  BuildBilinearFormForFESpace(const std::string & var_name,
                              mfem::ParFiniteElementSpace & fespace,
                              mfem::AssemblyLevel assembly_level);

  /**
   * Build a fresh ParNonlinearForm on the given FESpace using the same kernels as the main
   * system's nonlinear form for var_name. Caller owns the returned form.
   */
  std::shared_ptr<mfem::ParNonlinearForm>
  BuildNonlinearFormForFESpace(const std::string & var_name,
                               mfem::ParFiniteElementSpace & fespace,
                               mfem::AssemblyLevel assembly_level);

  /**
   * Return the essential boundary attribute marker array for a given trial variable.
   * The returned array has size == pmesh.bdr_attributes.Max() with 1 at essential boundaries.
   */
  mfem::Array<int> & GetEssentialBoundaryMarkers(const std::string & var_name);

  /**
   * Return the essentially constrained true dofs of a given trial variable: those on
   * essential boundaries and those set by essential constraints within subdomains.
   */
  const mfem::Array<int> & GetEssentialTrueDofs(const std::string & var_name) const;

  /// @returns Whether any essential constraint acts on trial variable @p var_name
  virtual bool HasEssentialConstraints(const std::string & var_name) const;

  /// @returns Whether this EquationSystem includes complex components
  virtual bool IsComplex() const { return false; }
  /// @returns Whether this EquationSystem represents an eigenproblem
  virtual bool IsEigen() const { return false; }
  /// @returns Whether this EquationSystem has time-dependent components
  virtual bool IsTimeDependent() const { return false; }
  /// @returns Whether this is a multivariate (maybe mixed) equation system, counting both field
  /// and global scalar variables
  bool IsMultivariate() const
  {
    return _test_var_names.size() + _global_scalar_var_names.size() > 1;
  }
  /// @returns Whether nonlinear integrators are present in the equation system
  bool IsNonlinear() const { return _non_linear; }

  /// Build all forms comprising this EquationSystem
  virtual void BuildEquationSystem();

protected:
  /// Add coupled variable to EquationSystem.
  virtual void AddCoupledVariableNameIfMissing(const std::string & coupled_var_name);
  /// Add eliminated variable to EquationSystem.
  virtual void AddEliminatedVariableNameIfMissing(const std::string & eliminated_var_name);
  /// Add test variable to EquationSystem.
  virtual void AddTestVariableNameIfMissing(const std::string & test_var_name);
  /// Set trial variable names from subset of coupled variables that have an associated test variable.
  virtual void SetTrialVariableNames();

  /// Error if any variable that @p map holds strongly constrained DoFs for is not
  /// a trial variable of this system. Essential BCs and constraints do not create
  /// an equation for the variable they act on; they rely on one already existing,
  /// and are only ever applied while iterating the trial variables, so a variable
  /// missing from that set would have them silently dropped.
  template <typename T>
  void CheckConstrainedVariablesAreTrialVariables(
      const Moose::MFEM::NamedFieldsMap<std::vector<std::shared_ptr<T>>> & map) const;

  /// Deletes the HypreParMatrix associated with any pointer stored in _h_blocks,
  /// and then proceeds to delete all dynamically allocated memory for _h_blocks
  /// itself, resetting all dimensions to zero.
  void DeleteHBlocks();

  /// Deletes the HypreParMatrix associated with any pointer stored in _jacobian_blocks,
  /// and then proceeds to delete all dynamically allocated memory for _jacobian_blocks
  /// itself, resetting all dimensions to zero.
  void DeleteJacobianBlocks();

  bool VectorContainsName(const std::vector<std::string> & the_vector,
                          const std::string & name) const;

  /// Apply essential constraints associated with var_name to set true DoFs of trial_gf, and update
  /// markers of all essential boundaries
  virtual void ApplyEssentialConstraint(const std::string & var_name,
                                        mfem::ParGridFunction & trial_gf,
                                        mfem::Array<int> & global_bdr_markers,
                                        mfem::Array<int> & global_ess_tdofs);
  /// Update essential boundary markers and all constrained true DoF lists and values
  virtual void ApplyEssentialConstraints();
  /// Perform trivial eliminations of coupled variables lacking corresponding test variables
  virtual void EliminateCoupledVariables();
  /// Build linear forms and eliminate constrained DoFs
  virtual void BuildLinearForms();
  /// Build non-linear action forms
  virtual void BuildNonlinearForms();
  /// Build bilinear forms (diagonal Jacobian contributions)
  virtual void BuildBilinearForms();
  /// Build mixed bilinear forms (off-diagonal Jacobian contributions)
  virtual void BuildMixedBilinearForms();
  /// Build the linear forms, coefficients and right hand sides arising from global scalar kernels
  /// and from the kernels and boundary conditions coupling field and global scalar variables.
  /// Called after BuildLinearForms(), so may add to the assembled linear forms of field variables.
  virtual void BuildGlobalScalarForms();

  /// Record the variables a global scalar kernel acts on, given its trial variable after mapping
  /// time derivatives to the variables they are derivatives of
  void RegisterGlobalScalarVariables(const MFEMGlobalScalarKernel & kernel,
                                     const std::string & trial_var_name);
  /// Record the variables a global scalar coupling kernel acts on, given its trial variable after
  /// mapping time derivatives to the variables they are derivatives of
  void RegisterGlobalScalarVariables(const MFEMGlobalScalarCouplingKernel & kernel,
                                     const std::string & trial_var_name);
  /// Record the variables a global scalar coupling boundary condition acts on, given its trial
  /// variable after mapping time derivatives to the variables they are derivatives of
  void RegisterGlobalScalarVariables(const MFEMGlobalScalarCouplingBC & bc,
                                     const std::string & trial_var_name);
  /// Record the variables coupled by a kernel or boundary condition coupling a field variable and
  /// a global scalar variable, @p global_scalar_test indicating whether the test variable is the
  /// global scalar one
  void RegisterGlobalScalarCouplingVariables(bool global_scalar_test,
                                             const std::string & test_var_name,
                                             const std::string & trial_var_name);
  /// Append @p name to @p names unless already present
  void AddNameIfMissing(std::vector<std::string> & names, const std::string & name);
  /// Error unless every global scalar variable both has an equation and is acted on in this system,
  /// and every field variable coupled to a global scalar variable is a trial variable
  void CheckGlobalScalarCouplings() const;

  /// Record the variables a global scalar kernel, or a kernel or boundary condition coupling field
  /// and global scalar variables, acts on, and add it to @p objects_map, keyed by test variable and
  /// @p trial_var_name, its trial variable after mapping time derivatives to the variables they
  /// are derivatives of
  template <typename T>
  void AddToGlobalScalarMap(
      NamedFieldsMap<NamedFieldsMap<std::vector<std::shared_ptr<T>>>> & objects_map,
      const std::string & trial_var_name,
      std::shared_ptr<T> object);

  /// Build and assemble in @p lfs the linear forms of the couplings between field and global scalar
  /// variables made by the domain integrators of @p kernels_map and the boundary integrators of
  /// @p bcs_map, named according to test and trial variables
  void BuildGlobalScalarCouplingForms(
      NamedFieldsMap<NamedFieldsMap<mfem::ParLinearForm>> & lfs,
      const NamedFieldsMap<
          NamedFieldsMap<std::vector<std::shared_ptr<MFEMGlobalScalarCouplingKernel>>>> &
          kernels_map,
      const NamedFieldsMap<
          NamedFieldsMap<std::vector<std::shared_ptr<MFEMGlobalScalarCouplingBC>>>> & bcs_map)
      const;

  /// @returns The linear form in @p lfs coupling @p test_var_name and @p trial_var_name, adding a
  /// zero one on the space of whichever of the two is the field variable if it is missing
  mfem::ParLinearForm &
  GetGlobalScalarCouplingForm(NamedFieldsMap<NamedFieldsMap<mfem::ParLinearForm>> & lfs,
                              const std::string & test_var_name,
                              const std::string & trial_var_name) const;

  /// Add the coefficients and right hand sides of the global scalar kernels in @p kernels_map to
  /// @p matrix and @p rhs, whose rows and columns are ordered as _global_scalar_var_names
  void AddGlobalScalarKernelContributions(
      const NamedFieldsMap<NamedFieldsMap<std::vector<std::shared_ptr<MFEMGlobalScalarKernel>>>> &
          kernels_map,
      mfem::DenseMatrix & matrix,
      mfem::Vector & rhs) const;

  /// @returns Position of global scalar variable @p var_name among the global scalar variables
  /// solved for
  std::size_t GlobalScalarVarIndex(const std::string & var_name) const;

  /// Whether @p var_name names a global scalar variable rather than a field variable
  bool IsGlobalScalarVariable(const std::string & var_name) const;

  /// Form the blocks of the system matrix, and the parts of the solution and right hand side
  /// vectors, involving global scalar variables
  void FormGlobalScalarBlocks(mfem::BlockVector & trueX, mfem::BlockVector & trueRHS);

  /// Form linear components of system based on on- and off-diagonal bilinear form
  /// contributions, populate solution and RHS vectors of true DoFs, and apply constraints.
  virtual void FormLinearSystem(mfem::OperatorHandle & op,
                                mfem::BlockVector & trueX,
                                mfem::BlockVector & trueRHS);
  using mfem::Operator::FormSystemOperator;
  /// Form matrix-free representation of linear components of system operator.
  /// Used when EquationSystem assembly level is set to 'FULL', 'ELEMENT', 'PARTIAL', or 'NONE'.
  virtual void FormSystemOperator(mfem::OperatorHandle & op,
                                  mfem::BlockVector & trueX,
                                  mfem::BlockVector & trueRHS);
  /// Form matrix representation of linear components of system operator as a HypreParMatrix.
  /// Used when EquationSystem assembly level is set to 'LEGACY'.
  virtual void FormSystemMatrix(mfem::OperatorHandle & op,
                                mfem::BlockVector & trueX,
                                mfem::BlockVector & trueRHS);
  /// Compute Jacobian matrix at the provided vector of true DoFs of trial variables
  void FormJacobianMatrix(const mfem::Vector & u);

  /**
   * Template method for applying BilinearFormIntegrators on domains from kernels to a BilinearForm,
   * or MixedBilinearForm
   */
  template <class FormType>
  void ApplyDomainBLFIntegrators(
      const std::string & trial_var_name,
      const std::string & test_var_name,
      std::shared_ptr<FormType> form,
      NamedFieldsMap<NamedFieldsMap<std::vector<std::shared_ptr<MFEMKernel>>>> & kernels_map,
      std::optional<mfem::real_t> scale_factor = std::nullopt);

  /**
   * Apply domain LinearFormIntegrators from kernels to the linear form associated with the
   * supplied test variable.
   */
  void ApplyDomainLFIntegrators(
      const std::string & test_var_name,
      std::shared_ptr<mfem::ParLinearForm> form,
      NamedFieldsMap<NamedFieldsMap<std::vector<std::shared_ptr<MFEMKernel>>>> & kernels_map);

  /**
   * Apply domain NonlinearFormIntegrators from kernels to the nonlinear form associated with the
   * supplied test variable.
   */
  void ApplyDomainNLFIntegrators(
      const std::string & test_var_name,
      std::shared_ptr<mfem::ParNonlinearForm> form,
      NamedFieldsMap<NamedFieldsMap<std::vector<std::shared_ptr<MFEMKernel>>>> & kernels_map,
      std::optional<mfem::real_t> scale_factor = std::nullopt);

  /**
   * Template method for applying BilinearFormIntegrators on boundaries from integrated boundary
   * conditions to a BilinearForm, or MixedBilinearForm.
   */
  template <class FormType>
  void ApplyBoundaryBLFIntegrators(
      const std::string & trial_var_name,
      const std::string & test_var_name,
      std::shared_ptr<FormType> form,
      NamedFieldsMap<NamedFieldsMap<std::vector<std::shared_ptr<MFEMIntegratedBC>>>> &
          integrated_bc_map,
      std::optional<mfem::real_t> scale_factor = std::nullopt);

  /**
   * Apply boundary LinearFormIntegrators from integrated boundary conditions to the linear form
   * associated with the supplied test variable.
   */
  void ApplyBoundaryLFIntegrators(
      const std::string & test_var_name,
      std::shared_ptr<mfem::ParLinearForm> form,
      NamedFieldsMap<NamedFieldsMap<std::vector<std::shared_ptr<MFEMIntegratedBC>>>> &
          integrated_bc_map);

  /**
   * Apply boundary NonlinearFormIntegrators from integrated boundary conditions to the nonlinear
   * form associated with the supplied test variable.
   */
  void ApplyBoundaryNLFIntegrators(
      const std::string & test_var_name,
      std::shared_ptr<mfem::ParNonlinearForm> form,
      NamedFieldsMap<NamedFieldsMap<std::vector<std::shared_ptr<MFEMIntegratedBC>>>> &
          integrated_bc_map,
      std::optional<mfem::real_t> scale_factor = std::nullopt);

  /// Names of all trial variables of kernels and boundary conditions
  /// added to this EquationSystem.
  std::vector<std::string> _coupled_var_names;
  /// Subset of _coupled_var_names of all variables corresponding to gridfunctions with degrees of
  /// freedom that comprise the state vector of this EquationSystem. This will differ from
  /// _coupled_var_names when time derivatives or other eliminated variables are present.
  std::vector<std::string> _trial_var_names;
  /// Names of all coupled variables without a corresponding test variable.
  std::vector<std::string> _eliminated_var_names;
  /// Pointers to coupled variables not part of the reduced EquationSystem.
  Moose::MFEM::GridFunctions _eliminated_variables;
  /// Names of all test variables corresponding to linear forms in this equation system
  std::vector<std::string> _test_var_names;
  /// Pointers to finite element spaces associated with test variables.
  std::vector<mfem::ParFiniteElementSpace *> _test_pfespaces;
  /// Pointers to finite element spaces associated with coupled variables.
  std::vector<mfem::ParFiniteElementSpace *> _coupled_pfespaces;

  // Components of weak form, named according to test variable
  NamedFieldsMap<mfem::ParBilinearForm> _blfs;
  NamedFieldsMap<mfem::ParLinearForm> _lfs;
  NamedFieldsMap<mfem::ParNonlinearForm> _nlfs;
  NamedFieldsMap<NamedFieldsMap<mfem::ParMixedBilinearForm>> _mblfs; // named according to trial var

  /// Gridfunctions holding essential constraints from Dirichlet BCs
  std::vector<std::unique_ptr<mfem::ParGridFunction>> _var_ess_constraints;
  std::vector<mfem::Array<int>> _ess_tdof_lists;
  std::vector<mfem::Array<int>> _ess_bdr_markers;

  mfem::Array2D<const mfem::HypreParMatrix *> _h_blocks, _jacobian_blocks;
  /// Arrays to store kernels to act on each component of weak form.
  /// Named according to test and trial variables.
  NamedFieldsMap<NamedFieldsMap<std::vector<std::shared_ptr<MFEMKernel>>>> _kernels_map;
  /// Arrays to store integrated BCs to act on each component of weak form.
  /// Named according to test and trial variables.
  NamedFieldsMap<NamedFieldsMap<std::vector<std::shared_ptr<MFEMIntegratedBC>>>> _integrated_bc_map;
  /// Arrays to store essential BCs to act on each component of weak form.
  /// Named according to test variable.
  NamedFieldsMap<std::vector<std::shared_ptr<MFEMEssentialBC>>> _essential_bc_map;
  /// Arrays to store essential domain constraints to act on each component of weak form.
  /// Named according to trial variable.
  NamedFieldsMap<std::vector<std::shared_ptr<MFEMEssentialConstraint>>> _essential_constraint_map;

  /// Names of the global scalar variables solved for, in the order of their blocks after those of
  /// the field variables. Each has an equation (is a test variable) and is a trial variable.
  std::vector<std::string> _global_scalar_var_names;
  /// Names of the global scalar variables that kernels add left hand side terms for, after mapping
  /// time derivatives to the variables they are derivatives of.
  std::vector<std::string> _global_scalar_coupled_var_names;
  /// Names of the field variables that coupling kernels couple to global scalar variables, as test
  /// or trial variables, after mapping time derivatives to the variables they are derivatives of.
  std::vector<std::string> _global_scalar_coupled_field_var_names;
  /// Pairs of test and trial global scalar variables coupled by bilinear global scalar kernels,
  /// after mapping time derivatives to the variables they are derivatives of. These determine which
  /// off-diagonal blocks of the system matrix coupling global scalar variables are present.
  std::set<std::pair<std::string, std::string>> _global_scalar_bilinear_couplings;
  /// Replicated values of the problem's global scalar variables
  GlobalScalarVariables * _global_scalar_variables = nullptr;
  /// Communicator over which global scalar variable values are replicated
  MPI_Comm _comm = MPI_COMM_NULL;
  /// Kernels acting only on global scalar variables, named according to test and trial variables.
  NamedFieldsMap<NamedFieldsMap<std::vector<std::shared_ptr<MFEMGlobalScalarKernel>>>>
      _global_scalar_kernels_map;
  /// Kernels coupling field and global scalar variables, named according to test and trial
  /// variables.
  NamedFieldsMap<NamedFieldsMap<std::vector<std::shared_ptr<MFEMGlobalScalarCouplingKernel>>>>
      _global_scalar_coupling_kernels_map;
  /// Boundary conditions coupling field and global scalar variables, named according to test and
  /// trial variables.
  NamedFieldsMap<NamedFieldsMap<std::vector<std::shared_ptr<MFEMGlobalScalarCouplingBC>>>>
      _global_scalar_coupling_bcs_map;
  /// Linear forms coupling field and global scalar variables, named according to test and trial
  /// variables. Each is on the space of whichever of the two is the field variable.
  NamedFieldsMap<NamedFieldsMap<mfem::ParLinearForm>> _global_scalar_coupling_lfs;
  /// Coefficients of global scalar trial variables (columns) in the equations of global scalar test
  /// variables (rows), both ordered as _global_scalar_var_names
  mfem::DenseMatrix _global_scalar_matrix;
  /// Right hand sides of the equations of the global scalar variables, ordered as
  /// _global_scalar_var_names
  mfem::Vector _global_scalar_rhs;

  // Operator handle for the jacobian
  mutable mfem::OperatorHandle _jacobian;
  // Operator handle for the linear components of the system operator
  mutable mfem::OperatorHandle _linear_operator;
  mfem::AssemblyLevel _assembly_level;

  // Pointer to GridFunctions to enable updates during nonlinear iterations
  Moose::MFEM::GridFunctions * _gfuncs;
  // Array storing block offsets of solution and residual vector
  mfem::Array<int> _block_true_offsets;
  // Non-owning pointer to the vector passed into the most recent GetGradient() call.
  mutable const mfem::Vector * _linearization_point = nullptr;
  // Boolean indicating if EquationSystem contains nonlinear integrators
  bool _non_linear = false;
  // Whether an external object (e.g. solver) requires Jacobian/gradient information.
  bool _gradient_required = false;
  // Coefficient manager notified when trial variables are updated, so that stored projections
  // of solution-dependent coefficients are invalidated.
  CoefficientManager * _coefficient_manager = nullptr;

private:
  /// Disallowed inherited method
  using mfem::Operator::RecoverFEMSolution;
};

template <typename T>
void
EquationSystem::CheckConstrainedVariablesAreTrialVariables(
    const Moose::MFEM::NamedFieldsMap<std::vector<std::shared_ptr<T>>> & map) const
{
  for (const auto & [var_name, objects] : map)
    if (!VectorContainsName(_trial_var_names, var_name))
      mooseError("MFEM variable '",
                 var_name,
                 "' has an object of type '",
                 MooseUtils::prettyCppType(objects->front().get()),
                 "' applied to it, but it is not a trial variable of the equation system. "
                 "Add a kernel acting on '",
                 var_name,
                 "', or remove it.");
}

template <typename T>
void
EquationSystem::AddToGlobalScalarMap(
    NamedFieldsMap<NamedFieldsMap<std::vector<std::shared_ptr<T>>>> & objects_map,
    const std::string & trial_var_name,
    std::shared_ptr<T> object)
{
  RegisterGlobalScalarVariables(*object, trial_var_name);
  const auto & test_var_name = object->getTestVariableName();
  if (!objects_map.Has(test_var_name))
    objects_map.Register(test_var_name,
                         std::make_shared<NamedFieldsMap<std::vector<std::shared_ptr<T>>>>());
  auto & test_map = objects_map.GetRef(test_var_name);
  if (!test_map.Has(trial_var_name))
    test_map.Register(trial_var_name, std::make_shared<std::vector<std::shared_ptr<T>>>());
  test_map.GetRef(trial_var_name).push_back(std::move(object));
}

template <class FormType>
void
EquationSystem::ApplyDomainBLFIntegrators(
    const std::string & trial_var_name,
    const std::string & test_var_name,
    std::shared_ptr<FormType> form,
    NamedFieldsMap<NamedFieldsMap<std::vector<std::shared_ptr<MFEMKernel>>>> & kernels_map,
    std::optional<mfem::real_t> scale_factor)
{
  if (kernels_map.Has(test_var_name) && kernels_map.Get(test_var_name)->Has(trial_var_name))
  {
    auto kernels = kernels_map.GetRef(test_var_name).GetRef(trial_var_name);
    for (auto & kernel : kernels)
    {
      mfem::BilinearFormIntegrator * integ = kernel->createBFIntegrator();

      if (integ)
      {
        if (scale_factor.has_value())
          integ = new ScaleIntegrator(integ, scale_factor.value(), true);
        kernel->isDGKernel() ? form->AddInteriorFaceIntegrator(std::move(integ))
        : kernel->isSubdomainRestricted()
            ? form->AddDomainIntegrator(std::move(integ), kernel->getSubdomainMarkers())
            : form->AddDomainIntegrator(std::move(integ));
      }
    }
  }
}

template <class FormType>
void
EquationSystem::ApplyBoundaryBLFIntegrators(
    const std::string & trial_var_name,
    const std::string & test_var_name,
    std::shared_ptr<FormType> form,
    NamedFieldsMap<NamedFieldsMap<std::vector<std::shared_ptr<MFEMIntegratedBC>>>> &
        integrated_bc_map,
    std::optional<mfem::real_t> scale_factor)
{
  if (integrated_bc_map.Has(test_var_name) &&
      integrated_bc_map.Get(test_var_name)->Has(trial_var_name))
  {
    auto bcs = integrated_bc_map.GetRef(test_var_name).GetRef(trial_var_name);
    for (auto & bc : bcs)
    {
      mfem::BilinearFormIntegrator * integ = bc->createBFIntegrator();

      if (integ)
      {
        if (scale_factor.has_value())
          integ = new ScaleIntegrator(integ, scale_factor.value(), true);
        bc->isDGBC() ? bc->isBoundaryRestricted()
                           ? form->AddBdrFaceIntegrator(std::move(integ), bc->getBoundaryMarkers())
                           : form->AddBdrFaceIntegrator(std::move(integ))
        : bc->isBoundaryRestricted()
            ? form->AddBoundaryIntegrator(std::move(integ), bc->getBoundaryMarkers())
            : form->AddBoundaryIntegrator(std::move(integ));
      }
    }
  }
}

} // namespace Moose::MFEM

#endif
