//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "EquationSystem.h"
#include "MFEMLinearSolverBase.h"
#include "CoefficientManager.h"
#include "MFEMGlobalScalarVariableUtils.h"
#include "libmesh/int_range.h"

namespace Moose::MFEM
{

EquationSystem::~EquationSystem()
{
  DeleteHBlocks();
  DeleteJacobianBlocks();
}

void
EquationSystem::DeleteHBlocks()
{
  for (const auto i : make_range(_h_blocks.NumRows()))
    for (const auto j : make_range(_h_blocks.NumCols()))
    {
      if (_jacobian_blocks.NumRows() && _jacobian_blocks(i, j) == _h_blocks(i, j))
        _jacobian_blocks(i, j) = nullptr;
      delete _h_blocks(i, j);
    }
  _h_blocks.DeleteAll();
}

void
EquationSystem::DeleteJacobianBlocks()
{
  for (const auto i : make_range(_jacobian_blocks.NumRows()))
    for (const auto j : make_range(_jacobian_blocks.NumCols()))
      if (!_h_blocks.NumRows() || _jacobian_blocks(i, j) != _h_blocks(i, j))
        delete _jacobian_blocks(i, j);
  _jacobian_blocks.DeleteAll();
}

bool
EquationSystem::VectorContainsName(const std::vector<std::string> & the_vector,
                                   const std::string & name) const
{
  return std::find(the_vector.begin(), the_vector.end(), name) != the_vector.end();
}

void
EquationSystem::AddCoupledVariableNameIfMissing(const std::string & coupled_var_name)
{
  if (!VectorContainsName(_coupled_var_names, coupled_var_name))
    _coupled_var_names.push_back(coupled_var_name);
}

void
EquationSystem::AddEliminatedVariableNameIfMissing(const std::string & eliminated_var_name)
{
  if (!VectorContainsName(_eliminated_var_names, eliminated_var_name))
    _eliminated_var_names.push_back(eliminated_var_name);
}

void
EquationSystem::AddTestVariableNameIfMissing(const std::string & test_var_name)
{
  if (!VectorContainsName(_test_var_names, test_var_name))
    _test_var_names.push_back(test_var_name);
}

void
EquationSystem::SetTrialVariableNames()
{
  // If a coupled variable has an equation associated with it,
  // add it to the set of trial variables.
  for (const auto & test_var_name : _test_var_names)
    if (VectorContainsName(_coupled_var_names, test_var_name))
      _trial_var_names.push_back(test_var_name);

  // Otherwise, add it to the set of eliminated variables.
  for (const auto & coupled_var_name : _coupled_var_names)
    if (!VectorContainsName(_test_var_names, coupled_var_name))
      _eliminated_var_names.push_back(coupled_var_name);
}

void
EquationSystem::AddKernel(std::shared_ptr<MFEMKernel> kernel)
{
  const auto & trial_var_name = kernel->getTrialVariableName();
  const auto & test_var_name = kernel->getTestVariableName();
  AddCoupledVariableNameIfMissing(trial_var_name);
  AddTestVariableNameIfMissing(test_var_name);
  // Register new kernels map if not present for the test variable
  if (!_kernels_map.Has(test_var_name))
  {
    auto kernel_field_map =
        std::make_shared<Moose::MFEM::NamedFieldsMap<std::vector<std::shared_ptr<MFEMKernel>>>>();
    _kernels_map.Register(test_var_name, std::move(kernel_field_map));
  }
  // Register new kernels map if not present for the test/trial variable pair
  if (!_kernels_map.Get(test_var_name)->Has(trial_var_name))
  {
    auto kernels = std::make_shared<std::vector<std::shared_ptr<MFEMKernel>>>();
    _kernels_map.Get(test_var_name)->Register(trial_var_name, std::move(kernels));
  }
  _kernels_map.GetRef(test_var_name).Get(trial_var_name)->push_back(std::move(kernel));
}

void
EquationSystem::AddIntegratedBC(std::shared_ptr<MFEMIntegratedBC> bc)
{
  const auto & trial_var_name = bc->getTrialVariableName();
  const auto & test_var_name = bc->getTestVariableName();
  AddCoupledVariableNameIfMissing(trial_var_name);
  AddTestVariableNameIfMissing(test_var_name);
  // Register new integrated bc map if not present for the test variable
  if (!_integrated_bc_map.Has(test_var_name))
  {
    auto integrated_bc_field_map = std::make_shared<
        Moose::MFEM::NamedFieldsMap<std::vector<std::shared_ptr<MFEMIntegratedBC>>>>();
    _integrated_bc_map.Register(test_var_name, std::move(integrated_bc_field_map));
  }
  // Register new integrated bc map if not present for the test/trial variable pair
  if (!_integrated_bc_map.Get(test_var_name)->Has(trial_var_name))
  {
    auto bcs = std::make_shared<std::vector<std::shared_ptr<MFEMIntegratedBC>>>();
    _integrated_bc_map.Get(test_var_name)->Register(trial_var_name, std::move(bcs));
  }
  _integrated_bc_map.GetRef(test_var_name).Get(trial_var_name)->push_back(std::move(bc));
}

void
EquationSystem::AddEssentialBC(std::shared_ptr<MFEMEssentialBC> bc)
{
  // Essential BCs act on a trial gridfunction and are applied while iterating the
  // trial variables, so they are keyed by trial variable name. The variable's
  // equation is established by its kernels; a BC does not create one, and Init
  // checks that one exists.
  const auto & trial_var_name = bc->getTrialVariableName();
  // Register new essential bc map if not present for the trial variable
  if (!_essential_bc_map.Has(trial_var_name))
  {
    auto bcs = std::make_shared<std::vector<std::shared_ptr<MFEMEssentialBC>>>();
    _essential_bc_map.Register(trial_var_name, std::move(bcs));
  }
  _essential_bc_map.GetRef(trial_var_name).push_back(std::move(bc));
}

void
EquationSystem::AddEssentialConstraint(std::shared_ptr<MFEMEssentialConstraint> constraint)
{
  const auto & trial_var_name = constraint->getTrialVariableName();
  // Register new essential constraint map if not present for the trial variable
  if (!_essential_constraint_map.Has(trial_var_name))
  {
    auto constraints = std::make_shared<std::vector<std::shared_ptr<MFEMEssentialConstraint>>>();
    _essential_constraint_map.Register(trial_var_name, std::move(constraints));
  }
  auto & constraints = _essential_constraint_map.GetRef(trial_var_name);
  for (const auto & other : constraints)
    constraint->checkDisjointSubdomains(*other);
  constraints.push_back(std::move(constraint));
}

void
EquationSystem::SetGlobalScalarVariables(GlobalScalarVariables & global_scalar_variables,
                                         MPI_Comm comm)
{
  _global_scalar_variables = &global_scalar_variables;
  _comm = comm;
}

bool
EquationSystem::HasGlobalScalarVariables() const
{
  return !_global_scalar_var_names.empty() || !_global_scalar_coupled_var_names.empty();
}

bool
EquationSystem::IsGlobalScalarVariable(const std::string & var_name) const
{
  return _global_scalar_variables->Has(var_name);
}

void
EquationSystem::AddGlobalScalarKernel(std::shared_ptr<MFEMGlobalScalarKernel> kernel)
{
  const auto & trial_var_name = kernel->getTrialVariableName();
  AddToGlobalScalarMap(_global_scalar_kernels_map, trial_var_name, std::move(kernel));
}

void
EquationSystem::AddGlobalScalarCouplingKernel(
    std::shared_ptr<MFEMGlobalScalarCouplingKernel> kernel)
{
  const auto & trial_var_name = kernel->getTrialVariableName();
  AddToGlobalScalarMap(_global_scalar_coupling_kernels_map, trial_var_name, std::move(kernel));
}

void
EquationSystem::AddGlobalScalarCouplingBC(std::shared_ptr<MFEMGlobalScalarCouplingBC> bc)
{
  const auto & trial_var_name = bc->getTrialVariableName();
  AddToGlobalScalarMap(_global_scalar_coupling_bcs_map, trial_var_name, std::move(bc));
}

void
EquationSystem::RegisterGlobalScalarVariables(const MFEMGlobalScalarKernel & kernel,
                                              const std::string & trial_var_name)
{
  AddNameIfMissing(_global_scalar_var_names, kernel.getTestVariableName());
  if (kernel.isBilinear())
  {
    AddNameIfMissing(_global_scalar_coupled_var_names, trial_var_name);
    _global_scalar_bilinear_couplings.emplace(kernel.getTestVariableName(), trial_var_name);
  }
}

void
EquationSystem::RegisterGlobalScalarVariables(const MFEMGlobalScalarCouplingKernel & kernel,
                                              const std::string & trial_var_name)
{
  RegisterGlobalScalarCouplingVariables(
      kernel.isGlobalScalarTest(), kernel.getTestVariableName(), trial_var_name);
}

void
EquationSystem::RegisterGlobalScalarVariables(const MFEMGlobalScalarCouplingBC & bc,
                                              const std::string & trial_var_name)
{
  RegisterGlobalScalarCouplingVariables(
      bc.isGlobalScalarTest(), bc.getTestVariableName(), trial_var_name);
}

void
EquationSystem::RegisterGlobalScalarCouplingVariables(bool global_scalar_test,
                                                      const std::string & test_var_name,
                                                      const std::string & trial_var_name)
{
  if (global_scalar_test)
  {
    AddNameIfMissing(_global_scalar_var_names, test_var_name);
    AddNameIfMissing(_global_scalar_coupled_field_var_names, trial_var_name);
  }
  else
  {
    AddNameIfMissing(_global_scalar_coupled_field_var_names, test_var_name);
    AddNameIfMissing(_global_scalar_coupled_var_names, trial_var_name);
  }
}

void
EquationSystem::AddNameIfMissing(std::vector<std::string> & names, const std::string & name)
{
  if (!VectorContainsName(names, name))
    names.push_back(name);
}

void
EquationSystem::CheckGlobalScalarCouplings() const
{
  for (const auto & var_name : _global_scalar_coupled_var_names)
    if (!VectorContainsName(_global_scalar_var_names, var_name))
      mooseError("Kernels act on MFEM global scalar variable '",
                 var_name,
                 "', but it has no equation in the equation system. Add a kernel with '",
                 var_name,
                 "' as its test variable.");
  for (const auto & var_name : _global_scalar_var_names)
    if (!VectorContainsName(_global_scalar_coupled_var_names, var_name))
      mooseError("MFEM global scalar variable '",
                 var_name,
                 "' has an equation, but no kernel acts on it, so the system would be singular. "
                 "Add a kernel with '",
                 var_name,
                 "' (or its time derivative) as its trial variable.");
  for (const auto & var_name : _global_scalar_coupled_field_var_names)
    if (!VectorContainsName(_trial_var_names, var_name))
      mooseError("Kernels couple MFEM variable '",
                 var_name,
                 "' to a global scalar variable, but it is not a trial variable of the equation "
                 "system. Add a kernel acting on '",
                 var_name,
                 "'.");
}

void
EquationSystem::Init(Moose::MFEM::GridFunctions & gridfunctions,
                     Moose::MFEM::ComplexGridFunctions & /*cmplx_gridfunctions*/,
                     mfem::AssemblyLevel assembly_level)
{
  _assembly_level = assembly_level;

  // Extract which coupled variables are to be trivially eliminated and which are trial variables
  SetTrialVariableNames();
  CheckConstrainedVariablesAreTrialVariables(_essential_bc_map);
  CheckConstrainedVariablesAreTrialVariables(_essential_constraint_map);
  CheckGlobalScalarCouplings();
  if (HasGlobalScalarVariables() && _assembly_level != mfem::AssemblyLevel::LEGACY)
    mooseError("MFEM global scalar variables are only supported with legacy assembly.");

  for (auto & test_var_name : _test_var_names)
  {
    if (!gridfunctions.Has(test_var_name))
    {
      mooseError("MFEM variable ",
                 test_var_name,
                 " requested by equation system during initialization was "
                 "not found in gridfunctions");
    }
    // Store pointers to test FESpaces
    _test_pfespaces.push_back(gridfunctions.Get(test_var_name)->ParFESpace());
  }

  for (auto & trial_var_name : _trial_var_names)
  {
    if (!gridfunctions.Has(trial_var_name))
    {
      mooseError("MFEM variable ",
                 trial_var_name,
                 " requested by equation system during initialization was "
                 "not found in gridfunctions");
    }
    // Create auxiliary gridfunctions for storing essential constraints from Dirichlet conditions
    _var_ess_constraints.emplace_back(
        std::make_unique<mfem::ParGridFunction>(gridfunctions.Get(trial_var_name)->ParFESpace()));
  }

  // Store pointers to FESpaces of all coupled variables
  for (auto & coupled_var_name : _coupled_var_names)
    _coupled_pfespaces.push_back(gridfunctions.Get(coupled_var_name)->ParFESpace());

  // Store pointers to coupled variable GridFunctions that are to be eliminated prior to forming the
  // jacobian
  for (auto & eliminated_var_name : _eliminated_var_names)
    _eliminated_variables.Register(eliminated_var_name,
                                   gridfunctions.GetShared(eliminated_var_name));

  // Get a reference to the GridFunctions
  _gfuncs = &gridfunctions;
}

void
EquationSystem::ApplyEssentialConstraint(const std::string & var_name,
                                         mfem::ParGridFunction & trial_gf,
                                         mfem::Array<int> & global_bdr_markers,
                                         mfem::Array<int> & global_ess_tdofs)
{
  // A mesh without boundary elements, such as a periodic one, has no boundary attributes
  const auto & bdr_attributes = trial_gf.ParFESpace()->GetParMesh()->bdr_attributes;
  global_bdr_markers.SetSize(bdr_attributes.Size() ? bdr_attributes.Max() : 0, 0);
  global_ess_tdofs.HostWrite();
  global_ess_tdofs.SetSize(0);
  if (_essential_bc_map.Has(var_name))
    for (auto & bc : _essential_bc_map.GetRef(var_name))
    {
      // Set constrained DoFs values on essential boundaries
      bc->ApplyBC(trial_gf);
      // Fetch marker array labelling essential boundaries of current BC
      mfem::Array<int> ess_bdrs(bc->getBoundaryMarkers());
      // Add these boundary markers to the set of markers labelling all essential boundaries
      for (const auto i : make_range(ess_bdrs.Size()))
        global_bdr_markers[i] |= ess_bdrs[i];

      // Append to the global list so we can detect duplicate essential true DoFs below
      mfem::Array<int> ess_tdofs;
      trial_gf.ParFESpace()->GetEssentialTrueDofs(ess_bdrs, ess_tdofs);
      global_ess_tdofs.Append(ess_tdofs);
    }

  // Set constrained DoF values and append the constrained tdofs. The constraints on a variable act
  // on disjoint sets of subdomains and we error below if any one DoF is constrained more than once,
  // so they may be applied in any order.
  if (_essential_constraint_map.Has(var_name))
    for (auto & constraint : _essential_constraint_map.GetRef(var_name))
      constraint->ApplyConstraint(trial_gf, global_ess_tdofs);

  // We do not allow users to constrain the same DoFs more than once.
  // mfem::Array::Unique only drops *consecutive* duplicates, so the list must be sorted first.
  const int num_ess_tdofs = global_ess_tdofs.Size();
  global_ess_tdofs.Sort();
  global_ess_tdofs.Unique();
  if (global_ess_tdofs.Size() != num_ess_tdofs)
    mooseError("Duplicate essential true degrees of freedom for variable '",
               var_name,
               "'. Check for overlapping essential constraints or boundary conditions.");
}

void
EquationSystem::ApplyEssentialConstraints()
{
  _ess_tdof_lists.resize(_trial_var_names.size());
  _ess_bdr_markers.resize(_trial_var_names.size());
  for (const auto i : index_range(_trial_var_names))
  {
    const auto & trial_var_name = _trial_var_names.at(i);
    mfem::ParGridFunction & trial_gf = *_var_ess_constraints.at(i);

    // Make sure we update the size, if this mesh has changed recently for instance
    trial_gf.Update();

    // Initial guess for iterative solvers (initial condition or the previous time step solution)
    trial_gf = _gfuncs->GetRef(trial_var_name);

    // Set strongly constrained DoFs of trial_gf and set essential bdr markers
    ApplyEssentialConstraint(
        trial_var_name, trial_gf, _ess_bdr_markers.at(i), _ess_tdof_lists.at(i));
  }
}

void
EquationSystem::EliminateCoupledVariables()
{
  for (const auto & test_var_name : _test_var_names)
    for (const auto & eliminated_var_name : _eliminated_var_names)
      if (_mblfs.Has(test_var_name) && _mblfs.Get(test_var_name)->Has(eliminated_var_name) &&
          !VectorContainsName(_test_var_names, eliminated_var_name))
      {
        auto & mblf = *_mblfs.Get(test_var_name)->Get(eliminated_var_name);
        mblf.AddMult(*_eliminated_variables.Get(eliminated_var_name), *_lfs.Get(test_var_name), -1);
      }
}

void
EquationSystem::FormLinearSystem(mfem::OperatorHandle & op,
                                 mfem::BlockVector & trueX,
                                 mfem::BlockVector & trueRHS)
{
  mooseAssert(_test_var_names.size() == _trial_var_names.size(),
              "Number of test and trial variables must be the same for block matrix assembly.");

  if (_assembly_level == mfem::AssemblyLevel::LEGACY)
    FormSystemMatrix(op, trueX, trueRHS);
  else
    FormSystemOperator(op, trueX, trueRHS);
}

void
EquationSystem::FormSystemOperator(mfem::OperatorHandle & op,
                                   mfem::BlockVector & trueX,
                                   mfem::BlockVector & trueRHS)
{
  mooseAssert(_test_var_names.size() == 1 && _test_var_names.size() == _trial_var_names.size(),
              "Non-legacy assembly is only supported for single test and trial variable systems");

  auto & test_var_name = _test_var_names.at(0);
  mfem::Vector aux_x, aux_rhs;
  mfem::OperatorPtr aux_a;

  auto blf = _blfs.Get(test_var_name);
  blf->FormLinearSystem(_ess_tdof_lists.at(0),
                        *_var_ess_constraints.at(0),
                        *_lfs.Get(test_var_name),
                        aux_a,
                        aux_x,
                        aux_rhs,
                        /*copy_interior=*/true);

  trueX.GetBlock(0) = aux_x;
  trueRHS.GetBlock(0) = aux_rhs;
  trueX.SyncFromBlocks();
  trueRHS.SyncFromBlocks();

  op.Reset(aux_a.Ptr());
  aux_a.SetOperatorOwner(false);
}

void
EquationSystem::FormSystemMatrix(mfem::OperatorHandle & op,
                                 mfem::BlockVector & trueX,
                                 mfem::BlockVector & trueRHS)
{
  // Allocate block operator, with the blocks of global scalar variables following those of fields
  DeleteHBlocks();
  _h_blocks.SetSize(_test_var_names.size() + _global_scalar_var_names.size(),
                    _trial_var_names.size() + _global_scalar_var_names.size());
  _h_blocks = nullptr;
  // Zero out RHS and sync memory
  trueRHS = 0.0;
  trueRHS.SyncToBlocks();

  for (const auto i : index_range(_test_var_names))
  {
    auto test_var_name = _test_var_names.at(i);

    for (const auto j : index_range(_trial_var_names))
    {
      auto trial_var_name = _trial_var_names.at(j);

      mfem::Vector aux_x, aux_rhs;
      mfem::ParLinearForm aux_lf(_test_pfespaces.at(i));
      mfem::HypreParMatrix * aux_a = new mfem::HypreParMatrix;

      if (test_var_name == trial_var_name)
      {
        mooseAssert(i == j, "Trial and test variables must have the same ordering.");
        auto blf = _blfs.Get(test_var_name);
        blf->FormLinearSystem(_ess_tdof_lists.at(j),
                              *_var_ess_constraints.at(j),
                              *_lfs.Get(test_var_name),
                              *aux_a,
                              aux_x,
                              aux_rhs,
                              /*copy_interior=*/true);
        trueX.GetBlock(j) = aux_x;
      }
      else if (_mblfs.Has(test_var_name) && _mblfs.Get(test_var_name)->Has(trial_var_name))
      {
        auto mblf = _mblfs.Get(test_var_name)->Get(trial_var_name);
        mblf->FormRectangularLinearSystem(_ess_tdof_lists.at(j),
                                          _ess_tdof_lists.at(i),
                                          *_var_ess_constraints.at(j),
                                          aux_lf = 0.,
                                          *aux_a,
                                          aux_x,
                                          aux_rhs);
      }
      else
        continue;

      trueRHS.GetBlock(i) += aux_rhs;
      _h_blocks(i, j) = aux_a;
    }
  }
  FormGlobalScalarBlocks(trueX, trueRHS);
  // Sync memory
  trueX.SyncFromBlocks();
  trueRHS.SyncFromBlocks();

  // Create monolithic matrix
  op.Reset(mfem::HypreParMatrixFromBlocks(_h_blocks));
}

void
EquationSystem::FormGlobalScalarBlocks(mfem::BlockVector & trueX, mfem::BlockVector & trueRHS)
{
  const auto num_fields = _trial_var_names.size();
  globalScalarValuesToTrueVector(
      *_global_scalar_variables, _global_scalar_var_names, trueX, num_fields, _comm);

  for (const auto i : index_range(_global_scalar_var_names))
  {
    const auto & global_scalar_var_name = _global_scalar_var_names[i];
    auto & global_scalar_rhs = trueRHS.GetBlock(num_fields + i);
    if (globalScalarTrueVSize(_comm))
      global_scalar_rhs.HostWrite()[0] = _global_scalar_rhs(i);

    // Blocks coupling global scalar variables, present where kernels couple them. Presence depends
    // only on the kernels, never on coefficient values, as building a block is collective. The
    // diagonal block is always present, if only as an explicit zero, so that the sizes of the block
    // row and column are defined.
    for (const auto j : index_range(_global_scalar_var_names))
      if (i == j || _global_scalar_bilinear_couplings.count(
                        {global_scalar_var_name, _global_scalar_var_names[j]}))
        _h_blocks(num_fields + i, num_fields + j) =
            globalScalarMatrix(_comm, _global_scalar_matrix(i, j)).release();

    // Blocks coupling the global scalar variable and field variables
    for (const auto j : index_range(_trial_var_names))
    {
      const auto & field_var_name = _trial_var_names[j];
      auto & fespace = *_test_pfespaces[j];

      // Row: l(u) in the equation of the global scalar variable. Its entries at essentially
      // constrained true DoFs of the field are eliminated, moving their contributions to the right
      // hand side.
      if (_global_scalar_coupling_lfs.Has(global_scalar_var_name) &&
          _global_scalar_coupling_lfs.GetRef(global_scalar_var_name).Has(field_var_name))
      {
        mfem::Vector row(fespace.GetTrueVSize());
        _global_scalar_coupling_lfs.GetRef(global_scalar_var_name)
            .GetRef(field_var_name)
            .ParallelAssemble(row);
        std::unique_ptr<mfem::HypreParMatrix> row_block(
            globalScalarColumnMatrix(fespace, row)->Transpose());
        const std::unique_ptr<mfem::HypreParMatrix> eliminated(
            row_block->EliminateCols(_ess_tdof_lists[j]));
        eliminated->Mult(-1.0, trueX.GetBlock(j), 1.0, global_scalar_rhs);
        _h_blocks(num_fields + i, j) = row_block.release();
      }

      // Column: s l(v) in the equation of the field variable. Its entries at essentially
      // constrained true DoFs of the field are zeroed, as those rows are identities.
      if (_global_scalar_coupling_lfs.Has(field_var_name) &&
          _global_scalar_coupling_lfs.GetRef(field_var_name).Has(global_scalar_var_name))
      {
        mfem::Vector column(fespace.GetTrueVSize());
        _global_scalar_coupling_lfs.GetRef(field_var_name)
            .GetRef(global_scalar_var_name)
            .ParallelAssemble(column);
        auto column_block = globalScalarColumnMatrix(fespace, column);
        column_block->EliminateRows(_ess_tdof_lists[j]);
        _h_blocks(j, num_fields + i) = column_block.release();
      }
    }
  }
}

void
EquationSystem::FormSystem(mfem::BlockVector & trueX, mfem::BlockVector & trueRHS)
{
  BuildEquationSystem();
  height = trueX.Size();
  width = trueRHS.Size();
  // Store block offsets
  _block_true_offsets.SetSize(trueX.NumBlocks() + 1);
  _block_true_offsets[0] = 0;
  for (const auto i : make_range(trueX.NumBlocks()))
    _block_true_offsets[i + 1] = trueX.BlockSize(i);
  _block_true_offsets.PartialSum();
  FormLinearSystem(_linear_operator, trueX, trueRHS);
}

void
EquationSystem::Mult(const mfem::Vector & sol, mfem::Vector & residual) const
{
  _linear_operator->Mult(sol, residual);

  if (IsNonlinear())
    ComputeNonlinearResidual(sol, residual);
}

void
EquationSystem::ComputeNonlinearResidual(const mfem::Vector & sol, mfem::Vector & residual) const
{
  mooseAssert(IsNonlinear(), "Should not be calling this method if our forms are not nonlinear");

  const mfem::BlockVector block_solution(const_cast<mfem::Vector &>(sol), _block_true_offsets);
  SetTrialVariablesFromTrueVectors(block_solution);

  mfem::BlockVector block_residual(residual, _block_true_offsets);
  for (unsigned int i = 0; i < _test_var_names.size(); i++)
  {
    auto & test_var_name = _test_var_names.at(i);
    auto nlf = _nlfs.GetShared(test_var_name);
    nlf->AddMult(block_solution.GetBlock(i), block_residual.GetBlock(i));
    block_residual.GetBlock(i).SyncAliasMemory(block_residual);
  }
}

void
EquationSystem::FormJacobianMatrix(const mfem::Vector & u)
{
  DeleteJacobianBlocks();
  _jacobian_blocks.SetSize(_h_blocks.NumRows(), _h_blocks.NumCols());
  _jacobian_blocks = nullptr;

  const mfem::BlockVector update_vector(const_cast<mfem::Vector &>(u), _block_true_offsets);
  for (const auto i : index_range(_test_var_names))
  {
    auto test_var_name = _test_var_names.at(i);
    if (_nlfs.Has(test_var_name))
    {
      auto nlf = _nlfs.Get(test_var_name);
      mfem::HypreParMatrix * nlf_jac =
          dynamic_cast<mfem::HypreParMatrix *>(&nlf->GetGradient(update_vector.GetBlock(i)));
      mooseAssert(nlf_jac,
                  "Jacobian contribution of nonlinear form associated with " + test_var_name +
                      " is not castable into a HypreParMatrix");
      _jacobian_blocks(i, i) = mfem::ParAdd(_h_blocks(i, i), nlf_jac);
    }
    else
      _jacobian_blocks(i, i) = _h_blocks(i, i);
    for (const auto j : make_range(std::size_t(_h_blocks.NumCols())))
      if (i != j) // nlf->GetGradient only contributes to on-diagonal blocks
        _jacobian_blocks(i, j) = _h_blocks(i, j);
  }
  // Equations of global scalar variables have no nonlinear contributions
  for (const auto i : make_range(_test_var_names.size(), std::size_t(_h_blocks.NumRows())))
    for (const auto j : make_range(std::size_t(_h_blocks.NumCols())))
      _jacobian_blocks(i, j) = _h_blocks(i, j);
  // Create monolithic matrix
  _jacobian.Reset(mfem::HypreParMatrixFromBlocks(_jacobian_blocks));
}

mfem::Operator &
EquationSystem::GetGradient(const mfem::Vector & u) const
{
  _linearization_point = &u;

  if (IsNonlinear())
  {
    if (_assembly_level != mfem::AssemblyLevel::LEGACY)
      mooseError("MFEM nonlinear solvers that require GetGradient() currently require legacy "
                 "assembly in EquationSystem.");
    const_cast<EquationSystem *>(this)->FormJacobianMatrix(u);
  }
  else
    _jacobian = _linear_operator;

  return *_jacobian;
}

void
EquationSystem::SetTrialVariablesFromTrueVectors(const mfem::BlockVector & trueX) const
{
  for (const auto i : index_range(_trial_var_names))
  {
    auto & trial_var_name = _trial_var_names.at(i);
    trueX.GetBlock(i).SyncMemory(trueX);
    _gfuncs->Get(trial_var_name)->Distribute(&(trueX.GetBlock(i)));
  }
  globalScalarValuesFromTrueVector(
      trueX, _trial_var_names.size(), _global_scalar_var_names, *_global_scalar_variables, _comm);
  // Solution variables changed: stored projections of solution-dependent coefficients are stale.
  if (_coefficient_manager)
    _coefficient_manager->markSolutionChanged();
}

void
EquationSystem::BuildLinearForms()
{
  // Register linear forms
  for (const auto i : index_range(_test_var_names))
  {
    auto test_var_name = _test_var_names.at(i);
    _lfs.Register(test_var_name, std::make_shared<mfem::ParLinearForm>(_test_pfespaces.at(i)));
    _lfs.GetRef(test_var_name) = 0.0;
  }

  for (auto & test_var_name : _test_var_names)
  {
    // Apply kernels
    auto lf = _lfs.GetShared(test_var_name);
    ApplyDomainLFIntegrators(test_var_name, lf, _kernels_map);
    ApplyBoundaryLFIntegrators(test_var_name, lf, _integrated_bc_map);
    lf->Assemble();
  }

  // Apply essential constraints on strongly constrained DoFs
  ApplyEssentialConstraints();

  // Eliminate trivially eliminated variables by subtracting contributions from linear forms
  EliminateCoupledVariables();
}

void
EquationSystem::BuildNonlinearForms()
{
  // Register non-linear Action forms
  for (const auto i : index_range(_test_var_names))
  {
    auto test_var_name = _test_var_names.at(i);
    _nlfs.Register(test_var_name, std::make_shared<mfem::ParNonlinearForm>(_test_pfespaces.at(i)));
    // Apply kernels
    auto nlf = _nlfs.GetShared(test_var_name);
    nlf->SetEssentialTrueDofs(_ess_tdof_lists.at(i));
    ApplyDomainNLFIntegrators(test_var_name, nlf, _kernels_map, std::nullopt);
    ApplyBoundaryNLFIntegrators(test_var_name, nlf, _integrated_bc_map, std::nullopt);
  }
}

void
EquationSystem::BuildBilinearForms()
{
  // Register bilinear forms
  for (const auto i : index_range(_test_var_names))
  {
    auto test_var_name = _test_var_names.at(i);
    _blfs.Register(test_var_name, std::make_shared<mfem::ParBilinearForm>(_test_pfespaces.at(i)));

    // Apply kernels
    auto blf = _blfs.GetShared(test_var_name);
    blf->SetAssemblyLevel(_assembly_level);
    ApplyBoundaryBLFIntegrators<mfem::ParBilinearForm>(
        test_var_name, test_var_name, blf, _integrated_bc_map);
    ApplyDomainBLFIntegrators<mfem::ParBilinearForm>(
        test_var_name, test_var_name, blf, _kernels_map);
    // Assemble
    blf->Assemble();
    blf->Finalize();
  }
}

void
EquationSystem::BuildMixedBilinearForms()
{
  // Register mixed bilinear forms. Note that not all combinations may
  // have a kernel.

  // Create mblf for each test/coupled variable pair with an added kernel.
  // Mixed bilinear forms with coupled variables that are not trial variables are
  // associated with contributions from eliminated variables.
  for (const auto i : index_range(_test_var_names))
  {
    auto test_var_name = _test_var_names.at(i);
    auto test_mblfs = std::make_shared<Moose::MFEM::NamedFieldsMap<mfem::ParMixedBilinearForm>>();
    for (const auto j : index_range(_coupled_var_names))
    {
      const auto & coupled_var_name = _coupled_var_names.at(j);
      auto mblf = std::make_shared<mfem::ParMixedBilinearForm>(_coupled_pfespaces.at(j),
                                                               _test_pfespaces.at(i));
      // Register MixedBilinearForm if kernels exist for it, and assemble kernels
      if (_kernels_map.Has(test_var_name) &&
          _kernels_map.Get(test_var_name)->Has(coupled_var_name) &&
          test_var_name != coupled_var_name)
      {
        mblf->SetAssemblyLevel(_assembly_level);
        // Apply all mixed kernels with this test/trial pair
        ApplyDomainBLFIntegrators<mfem::ParMixedBilinearForm>(
            coupled_var_name, test_var_name, mblf, _kernels_map);
        // Assemble mixed bilinear forms
        mblf->Assemble();
        mblf->Finalize();
        // Register mixed bilinear forms associated with a single trial variable
        // for the current test variable
        test_mblfs->Register(coupled_var_name, mblf);
      }
    }
    // Register all mixed bilinear form sets associated with a single test variable
    _mblfs.Register(test_var_name, test_mblfs);
  }
}

void
EquationSystem::BuildGlobalScalarForms()
{
  _global_scalar_coupling_lfs = NamedFieldsMap<NamedFieldsMap<mfem::ParLinearForm>>();
  BuildGlobalScalarCouplingForms(_global_scalar_coupling_lfs,
                                 _global_scalar_coupling_kernels_map,
                                 _global_scalar_coupling_bcs_map);

  _global_scalar_matrix.SetSize(_global_scalar_var_names.size());
  _global_scalar_matrix = 0.0;
  _global_scalar_rhs.SetSize(_global_scalar_var_names.size());
  _global_scalar_rhs = 0.0;
  AddGlobalScalarKernelContributions(
      _global_scalar_kernels_map, _global_scalar_matrix, _global_scalar_rhs);
}

void
EquationSystem::BuildGlobalScalarCouplingForms(
    NamedFieldsMap<NamedFieldsMap<mfem::ParLinearForm>> & lfs,
    const NamedFieldsMap<
        NamedFieldsMap<std::vector<std::shared_ptr<MFEMGlobalScalarCouplingKernel>>>> & kernels_map,
    const NamedFieldsMap<NamedFieldsMap<std::vector<std::shared_ptr<MFEMGlobalScalarCouplingBC>>>> &
        bcs_map) const
{
  for (const auto & [test_var_name, trial_kernels_map] : kernels_map)
    for (const auto & [trial_var_name, kernels] : *trial_kernels_map)
    {
      auto & lf = GetGlobalScalarCouplingForm(lfs, test_var_name, trial_var_name);
      for (const auto & kernel : *kernels)
        if (auto * integ = kernel->createCouplingLFIntegrator())
          kernel->isSubdomainRestricted()
              ? lf.AddDomainIntegrator(integ, kernel->getSubdomainMarkers())
              : lf.AddDomainIntegrator(integ);
    }

  for (const auto & [test_var_name, trial_bcs_map] : bcs_map)
    for (const auto & [trial_var_name, bcs] : *trial_bcs_map)
    {
      auto & lf = GetGlobalScalarCouplingForm(lfs, test_var_name, trial_var_name);
      for (const auto & bc : *bcs)
        if (auto * integ = bc->createCouplingLFIntegrator())
          bc->isBoundaryRestricted() ? lf.AddBoundaryIntegrator(integ, bc->getBoundaryMarkers())
                                     : lf.AddBoundaryIntegrator(integ);
    }

  for (const auto & test_lfs : lfs)
    for (const auto & trial_lf : *test_lfs.second)
      trial_lf.second->Assemble();
}

mfem::ParLinearForm &
EquationSystem::GetGlobalScalarCouplingForm(
    NamedFieldsMap<NamedFieldsMap<mfem::ParLinearForm>> & lfs,
    const std::string & test_var_name,
    const std::string & trial_var_name) const
{
  if (!lfs.Has(test_var_name))
    lfs.Register(test_var_name, std::make_shared<NamedFieldsMap<mfem::ParLinearForm>>());
  auto & test_lfs = lfs.GetRef(test_var_name);
  if (!test_lfs.Has(trial_var_name))
  {
    const auto & field_var_name =
        IsGlobalScalarVariable(test_var_name) ? trial_var_name : test_var_name;
    test_lfs.Register(
        trial_var_name,
        std::make_shared<mfem::ParLinearForm>(_gfuncs->Get(field_var_name)->ParFESpace()));
    test_lfs.GetRef(trial_var_name) = 0.0;
  }
  return test_lfs.GetRef(trial_var_name);
}

void
EquationSystem::AddGlobalScalarKernelContributions(
    const NamedFieldsMap<NamedFieldsMap<std::vector<std::shared_ptr<MFEMGlobalScalarKernel>>>> &
        kernels_map,
    mfem::DenseMatrix & matrix,
    mfem::Vector & rhs) const
{
  for (const auto & [test_var_name, trial_kernels_map] : kernels_map)
  {
    const auto i = GlobalScalarVarIndex(test_var_name);
    for (const auto & [trial_var_name, kernels] : *trial_kernels_map)
      for (const auto & kernel : *kernels)
      {
        if (kernel->isBilinear())
          matrix(i, GlobalScalarVarIndex(trial_var_name)) += kernel->computeBilinearValue();
        rhs(i) += kernel->computeLinearValue();
      }
  }
}

std::size_t
EquationSystem::GlobalScalarVarIndex(const std::string & var_name) const
{
  const auto it =
      std::find(_global_scalar_var_names.begin(), _global_scalar_var_names.end(), var_name);
  mooseAssert(it != _global_scalar_var_names.end(),
              "'" + var_name + "' is not a global scalar variable solved for by this system");
  return std::distance(_global_scalar_var_names.begin(), it);
}

void
EquationSystem::BuildEquationSystem()
{
  BuildBilinearForms();
  BuildMixedBilinearForms();
  BuildLinearForms();
  BuildGlobalScalarForms();
  BuildNonlinearForms();
}

void
EquationSystem::ApplyDomainLFIntegrators(
    const std::string & test_var_name,
    std::shared_ptr<mfem::ParLinearForm> form,
    NamedFieldsMap<NamedFieldsMap<std::vector<std::shared_ptr<MFEMKernel>>>> & kernels_map)
{
  if (kernels_map.Has(test_var_name) && kernels_map.Get(test_var_name)->Has(test_var_name))
  {
    auto kernels = kernels_map.GetRef(test_var_name).GetRef(test_var_name);
    for (auto & kernel : kernels)
    {
      mfem::LinearFormIntegrator * integ = kernel->createLFIntegrator();

      if (integ)
      {
        kernel->isSubdomainRestricted()
            ? form->AddDomainIntegrator(std::move(integ), kernel->getSubdomainMarkers())
            : form->AddDomainIntegrator(std::move(integ));
      }
    }
  }
}

void
EquationSystem::ApplyDomainNLFIntegrators(
    const std::string & test_var_name,
    std::shared_ptr<mfem::ParNonlinearForm> form,
    NamedFieldsMap<NamedFieldsMap<std::vector<std::shared_ptr<MFEMKernel>>>> & kernels_map,
    std::optional<mfem::real_t> scale_factor)
{
  if (kernels_map.Has(test_var_name))
    for (const auto & [trial_var_name, kernels] : kernels_map.GetRef(test_var_name))
      for (auto & kernel : *kernels)
        if (auto * integ = kernel->createNLIntegrator())
        {
          if (_gradient_required && (trial_var_name != test_var_name))
            mooseError("Support for off-diagonal MFEM nonlinear domain integrators in conjunction "
                       "with a nonlinear solver that requires a gradient is not currently "
                       "implemented. Kernel '",
                       kernel->name(),
                       "' contributes to test variable '",
                       test_var_name,
                       "' from trial variable '",
                       trial_var_name,
                       "'.");

          _non_linear = true;
          if (scale_factor.has_value())
            integ = new NLScaleIntegrator(integ, scale_factor.value(), true);
          kernel->isSubdomainRestricted()
              ? form->AddDomainIntegrator(std::move(integ), kernel->getSubdomainMarkers())
              : form->AddDomainIntegrator(std::move(integ));
        }
}

void
EquationSystem::ApplyBoundaryLFIntegrators(
    const std::string & test_var_name,
    std::shared_ptr<mfem::ParLinearForm> form,
    NamedFieldsMap<NamedFieldsMap<std::vector<std::shared_ptr<MFEMIntegratedBC>>>> &
        integrated_bc_map)
{
  if (integrated_bc_map.Has(test_var_name) &&
      integrated_bc_map.Get(test_var_name)->Has(test_var_name))
  {
    auto bcs = integrated_bc_map.GetRef(test_var_name).GetRef(test_var_name);
    for (auto & bc : bcs)
    {
      mfem::LinearFormIntegrator * integ = bc->createLFIntegrator();

      if (integ)
      {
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

void
EquationSystem::ApplyBoundaryNLFIntegrators(
    const std::string & test_var_name,
    std::shared_ptr<mfem::ParNonlinearForm> form,
    NamedFieldsMap<NamedFieldsMap<std::vector<std::shared_ptr<MFEMIntegratedBC>>>> &
        integrated_bc_map,
    std::optional<mfem::real_t> scale_factor)
{
  if (integrated_bc_map.Has(test_var_name))
    for (const auto & [trial_var_name, bcs] : integrated_bc_map.GetRef(test_var_name))
      for (auto & bc : *bcs)
        if (auto * integ = bc->createNLIntegrator())
        {
          if (_gradient_required && (test_var_name != trial_var_name))
            mooseError(
                "Support for Off-diagonal MFEM nonlinear boundary integrators in conjunction with "
                "a nonlinear solver that requires a gradient is not currently "
                "implemented. Boundary condition '",
                bc->name(),
                "' contributes to test variable '",
                test_var_name,
                "' from trial variable '",
                trial_var_name,
                "'.");

          _non_linear = true;
          if (scale_factor.has_value())
            integ = new NLScaleIntegrator(integ, scale_factor.value(), true);
          bc->isBoundaryRestricted()
              ? form->AddBoundaryIntegrator(std::move(integ), bc->getBoundaryMarkers())
              : form->AddBoundaryIntegrator(std::move(integ));
        }
}

const mfem::Vector &
EquationSystem::GetLinearizationPoint() const
{
  if (!_linearization_point)
    mooseError("EquationSystem::GetLinearizationPoint() called before GetGradient().");
  return *_linearization_point;
}

std::shared_ptr<mfem::ParBilinearForm>
EquationSystem::BuildBilinearFormForFESpace(const std::string & var_name,
                                            mfem::ParFiniteElementSpace & fespace,
                                            mfem::AssemblyLevel assembly_level)
{
  auto blf = std::make_shared<mfem::ParBilinearForm>(&fespace);
  blf->SetAssemblyLevel(assembly_level);
  ApplyBoundaryBLFIntegrators<mfem::ParBilinearForm>(var_name, var_name, blf, _integrated_bc_map);
  ApplyDomainBLFIntegrators<mfem::ParBilinearForm>(var_name, var_name, blf, _kernels_map);
  blf->Assemble();
  blf->Finalize();
  return blf;
}

std::shared_ptr<mfem::ParNonlinearForm>
EquationSystem::BuildNonlinearFormForFESpace(const std::string & var_name,
                                             mfem::ParFiniteElementSpace & fespace,
                                             mfem::AssemblyLevel /*assembly_level*/)
{
  auto nlf = std::make_shared<mfem::ParNonlinearForm>(&fespace);
  ApplyDomainNLFIntegrators(var_name, nlf, _kernels_map, std::nullopt);
  ApplyBoundaryNLFIntegrators(var_name, nlf, _integrated_bc_map, std::nullopt);
  return nlf;
}

mfem::Array<int> &
EquationSystem::GetEssentialBoundaryMarkers(const std::string & var_name)
{
  for (const auto i : index_range(_trial_var_names))
    if (_trial_var_names.at(i) == var_name)
      return _ess_bdr_markers.at(i);

  mooseError("No essential boundary markers found for variable '", var_name, "'.");
}

const mfem::Array<int> &
EquationSystem::GetEssentialTrueDofs(const std::string & var_name) const
{
  for (const auto i : index_range(_trial_var_names))
    if (_trial_var_names.at(i) == var_name)
      return _ess_tdof_lists.at(i);

  mooseError("No essential true dofs found for variable '", var_name, "'.");
}

bool
EquationSystem::HasEssentialConstraints(const std::string & var_name) const
{
  return _essential_constraint_map.Has(var_name);
}

} // namespace Moose::MFEM

#endif
