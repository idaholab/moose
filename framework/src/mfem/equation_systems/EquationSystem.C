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
#include "MFEMScalarVariableUtils.h"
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
EquationSystem::SetScalarVariables(ScalarVariables & scalar_variables, MPI_Comm comm)
{
  _scalar_variables = &scalar_variables;
  _comm = comm;
}

bool
EquationSystem::HasScalarVariables() const
{
  return !_scalar_var_names.empty() || !_scalar_coupled_var_names.empty();
}

bool
EquationSystem::IsScalarVariable(const std::string & var_name) const
{
  return _scalar_variables->Has(var_name);
}

void
EquationSystem::AddScalarKernel(std::shared_ptr<MFEMScalarKernel> kernel)
{
  const auto & test_var_name = kernel->getTestVariableName();
  const auto & trial_var_name = kernel->getTrialVariableName();
  RegisterScalarKernelVariables(*kernel, trial_var_name);
  AddToNestedMap(_scalar_kernels_map, test_var_name, trial_var_name, std::move(kernel));
}

void
EquationSystem::AddScalarCouplingKernel(std::shared_ptr<MFEMScalarCouplingKernel> kernel)
{
  const auto & test_var_name = kernel->getTestVariableName();
  const auto & trial_var_name = kernel->getTrialVariableName();
  RegisterScalarCouplingKernelVariables(*kernel, trial_var_name);
  AddToNestedMap(_scalar_coupling_kernels_map, test_var_name, trial_var_name, std::move(kernel));
}

void
EquationSystem::RegisterScalarKernelVariables(const MFEMScalarKernel & kernel,
                                              const std::string & trial_var_name)
{
  AddNameIfMissing(_scalar_var_names, kernel.getTestVariableName());
  if (kernel.isBilinear())
    AddNameIfMissing(_scalar_coupled_var_names, trial_var_name);
}

void
EquationSystem::RegisterScalarCouplingKernelVariables(const MFEMScalarCouplingKernel & kernel,
                                                      const std::string & trial_var_name)
{
  if (kernel.isScalarTest())
  {
    AddNameIfMissing(_scalar_var_names, kernel.getTestVariableName());
    AddNameIfMissing(_scalar_coupled_field_var_names, trial_var_name);
  }
  else
  {
    AddNameIfMissing(_scalar_coupled_field_var_names, kernel.getTestVariableName());
    AddNameIfMissing(_scalar_coupled_var_names, trial_var_name);
  }
}

void
EquationSystem::AddNameIfMissing(std::vector<std::string> & names, const std::string & name)
{
  if (std::find(names.begin(), names.end(), name) == names.end())
    names.push_back(name);
}

void
EquationSystem::CheckScalarCouplings() const
{
  for (const auto & var_name : _scalar_coupled_var_names)
    if (!VectorContainsName(_scalar_var_names, var_name))
      mooseError("Kernels act on MFEM scalar variable '",
                 var_name,
                 "', but it has no equation in the equation system. Add a kernel with '",
                 var_name,
                 "' as its test variable.");
  for (const auto & var_name : _scalar_var_names)
    if (!VectorContainsName(_scalar_coupled_var_names, var_name))
      mooseError("MFEM scalar variable '",
                 var_name,
                 "' has an equation, but no kernel acts on it, so the system would be singular. "
                 "Add a kernel with '",
                 var_name,
                 "' (or its time derivative) as its trial variable.");
  for (const auto & var_name : _scalar_coupled_field_var_names)
    if (!VectorContainsName(_trial_var_names, var_name))
      mooseError("Kernels couple MFEM variable '",
                 var_name,
                 "' to a scalar variable, but it is not a trial variable of the equation system. "
                 "Add a kernel acting on '",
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
  CheckScalarCouplings();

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

  if (!_scalar_var_names.empty() && _assembly_level != mfem::AssemblyLevel::LEGACY)
    mooseError("MFEM scalar variables are only supported with legacy assembly.");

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
  // Allocate block operator, with the blocks of scalar variables following those of fields
  DeleteHBlocks();
  _h_blocks.SetSize(_test_var_names.size() + _scalar_var_names.size(),
                    _trial_var_names.size() + _scalar_var_names.size());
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
  FormScalarBlocks(trueX, trueRHS);
  // Sync memory
  trueX.SyncFromBlocks();
  trueRHS.SyncFromBlocks();

  // Create monolithic matrix
  op.Reset(mfem::HypreParMatrixFromBlocks(_h_blocks));
}

namespace
{
/// Partitioning, in the format hypre is configured to use, of a single row or column of a
/// HypreParMatrix owned by rank 0
std::vector<HYPRE_BigInt>
ScalarPartitioning(MPI_Comm comm)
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

/// Build the HypreParMatrix with a single column whose entries are the true-DoF vector @p column
/// on @p fespace
mfem::HypreParMatrix *
ScalarColumnMatrix(mfem::ParFiniteElementSpace & fespace, const mfem::Vector & column)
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
  const auto scalar_partitioning = ScalarPartitioning(fespace.GetComm());
  return new mfem::HypreParMatrix(fespace.GetComm(),
                                  column.Size(),
                                  fespace.GlobalTrueVSize(),
                                  1,
                                  I.data(),
                                  J.data(),
                                  data.data(),
                                  fespace.GetTrueDofOffsets(),
                                  scalar_partitioning.data());
}

/// Build the 1x1 HypreParMatrix with entry @p value, owned by rank 0
mfem::HypreParMatrix *
ScalarScalarMatrix(MPI_Comm comm, mfem::real_t value)
{
  const auto num_rows = Moose::MFEM::scalarTrueVSize(comm);
  const int I[2] = {0, num_rows};
  const HYPRE_BigInt J[1] = {0};
  const auto scalar_partitioning = ScalarPartitioning(comm);
  return new mfem::HypreParMatrix(
      comm, num_rows, 1, 1, I, J, &value, scalar_partitioning.data(), scalar_partitioning.data());
}
}

void
EquationSystem::FormScalarBlocks(mfem::BlockVector & trueX, mfem::BlockVector & trueRHS)
{
  const auto num_fields = _trial_var_names.size();
  mfem::Vector scalar_rhs(_scalar_rhs);

  for (const auto i : index_range(_scalar_var_names))
  {
    const auto & scalar_var_name = _scalar_var_names[i];

    // Blocks coupling scalar variables. The diagonal block is always present, if only as an
    // explicit zero, so that the sizes of the block row and column are defined.
    const auto & bilinear_values = _scalar_bilinear_values[scalar_var_name];
    for (const auto j : index_range(_scalar_var_names))
    {
      const auto it = bilinear_values.find(_scalar_var_names[j]);
      if (i == j || it != bilinear_values.end())
        _h_blocks(num_fields + i, num_fields + j) =
            ScalarScalarMatrix(_comm, it != bilinear_values.end() ? it->second : 0.0);
    }

    // Blocks coupling the scalar variable and field variables
    for (const auto j : index_range(_trial_var_names))
    {
      const auto & field_var_name = _trial_var_names[j];
      auto & fespace = *_test_pfespaces[j];
      const auto * const ess_tdofs = _ess_tdof_lists[j].HostRead();
      const auto num_ess_tdofs = _ess_tdof_lists[j].Size();

      // Row: l(u) in the equation of the scalar variable. Its entries at essentially constrained
      // true DoFs of the field are eliminated, moving their contributions to the right hand side.
      if (_scalar_coupling_lfs.Has(scalar_var_name) &&
          _scalar_coupling_lfs.GetRef(scalar_var_name).Has(field_var_name))
      {
        mfem::Vector row(fespace.GetTrueVSize());
        _scalar_coupling_lfs.GetRef(scalar_var_name).GetRef(field_var_name).ParallelAssemble(row);
        auto * const row_data = row.HostReadWrite();
        const auto * const x_data = trueX.GetBlock(j).HostRead();
        mfem::real_t eliminated = 0.0;
        for (const auto k : make_range(num_ess_tdofs))
        {
          eliminated += row_data[ess_tdofs[k]] * x_data[ess_tdofs[k]];
          row_data[ess_tdofs[k]] = 0.0;
        }
        MPI_Allreduce(
            MPI_IN_PLACE, &eliminated, 1, mfem::MPITypeMap<mfem::real_t>::mpi_type, MPI_SUM, _comm);
        scalar_rhs(i) -= eliminated;

        std::unique_ptr<mfem::HypreParMatrix> column(ScalarColumnMatrix(fespace, row));
        _h_blocks(num_fields + i, j) = column->Transpose();
      }

      // Column: s l(v) in the equation of the field variable. Its entries at essentially
      // constrained true DoFs of the field are zeroed, as those rows are identities.
      if (_scalar_coupling_lfs.Has(field_var_name) &&
          _scalar_coupling_lfs.GetRef(field_var_name).Has(scalar_var_name))
      {
        mfem::Vector column(fespace.GetTrueVSize());
        _scalar_coupling_lfs.GetRef(field_var_name)
            .GetRef(scalar_var_name)
            .ParallelAssemble(column);
        auto * const column_data = column.HostReadWrite();
        for (const auto k : make_range(num_ess_tdofs))
          column_data[ess_tdofs[k]] = 0.0;
        _h_blocks(j, num_fields + i) = ScalarColumnMatrix(fespace, column);
      }
    }

    if (scalarTrueVSize(_comm))
      trueRHS.GetBlock(num_fields + i).HostWrite()[0] = scalar_rhs(i);
    scalarValueToTrueVector(
        _scalar_variables->GetRef(scalar_var_name), trueX.GetBlock(num_fields + i), _comm);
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
  // Scalar equations have no nonlinear contributions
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
  for (const auto i : index_range(_scalar_var_names))
  {
    const auto & block = trueX.GetBlock(_trial_var_names.size() + i);
    block.SyncMemory(trueX);
    scalarValueFromTrueVector(block, _scalar_variables->GetRef(_scalar_var_names[i]), _comm);
  }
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
EquationSystem::BuildScalarForms()
{
  _scalar_coupling_lfs = NamedFieldsMap<NamedFieldsMap<mfem::ParLinearForm>>();
  for (const auto & [test_var_name, trial_kernels_map] : _scalar_coupling_kernels_map)
  {
    auto test_lfs = std::make_shared<NamedFieldsMap<mfem::ParLinearForm>>();
    for (const auto & [trial_var_name, kernels] : *trial_kernels_map)
    {
      const auto & field_var_name =
          IsScalarVariable(test_var_name) ? trial_var_name : test_var_name;
      test_lfs->Register(
          trial_var_name,
          BuildScalarCouplingForm(*_gfuncs->Get(field_var_name)->ParFESpace(), *kernels));
    }
    _scalar_coupling_lfs.Register(test_var_name, std::move(test_lfs));
  }

  _scalar_bilinear_values.clear();
  _scalar_rhs.SetSize(_scalar_var_names.size());
  _scalar_rhs = 0.0;
  for (const auto & [test_var_name, trial_kernels_map] : _scalar_kernels_map)
    for (const auto & [trial_var_name, kernels] : *trial_kernels_map)
      AddScalarKernelContributions(test_var_name, trial_var_name, *kernels, 1.0);
}

std::shared_ptr<mfem::ParLinearForm>
EquationSystem::BuildScalarCouplingForm(
    mfem::ParFiniteElementSpace & fespace,
    const std::vector<std::shared_ptr<MFEMScalarCouplingKernel>> & kernels) const
{
  auto lf = std::make_shared<mfem::ParLinearForm>(&fespace);
  for (const auto & kernel : kernels)
    if (auto * integ = kernel->createLFIntegrator())
      kernel->isSubdomainRestricted()
          ? lf->AddDomainIntegrator(integ, kernel->getSubdomainMarkers())
          : lf->AddDomainIntegrator(integ);
  lf->Assemble();
  return lf;
}

mfem::real_t
EquationSystem::AddScalarKernelContributions(
    const std::string & test_var_name,
    const std::string & trial_var_name,
    const std::vector<std::shared_ptr<MFEMScalarKernel>> & kernels,
    mfem::real_t scale_factor)
{
  const auto i = ScalarVarIndex(test_var_name);
  mfem::real_t added_value = 0.0;
  for (const auto & kernel : kernels)
  {
    added_value += scale_factor * kernel->computeBilinearValue();
    _scalar_rhs(i) += scale_factor * kernel->computeLinearValue();
  }
  _scalar_bilinear_values[test_var_name][trial_var_name] += added_value;
  return added_value;
}

std::size_t
EquationSystem::ScalarVarIndex(const std::string & var_name) const
{
  const auto it = std::find(_scalar_var_names.begin(), _scalar_var_names.end(), var_name);
  mooseAssert(it != _scalar_var_names.end(),
              "'" + var_name + "' is not a scalar variable solved for by this system");
  return std::distance(_scalar_var_names.begin(), it);
}

void
EquationSystem::BuildEquationSystem()
{
  BuildBilinearForms();
  BuildMixedBilinearForms();
  BuildScalarForms();
  BuildLinearForms();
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
