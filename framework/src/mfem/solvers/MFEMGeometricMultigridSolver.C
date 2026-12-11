//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMGeometricMultigridSolver.h"
#include "MFEMProblem.h"
#include "EquationSystem.h"

registerMooseObject("MooseApp", MFEMGeometricMultigridSolver);

MFEMGeometricMultigridSolver::MGProxy::MGProxy(MFEMGeometricMultigridSolver & owner) : _owner(owner)
{
  // MGProxy is installed as a preconditioner, so Mult() should overwrite its output vector rather
  // than treating it as an initial iterate. This matches MFEM's
  // IterativeSolver::SetPreconditioner() convention, which sets the preconditioner's iterative_mode
  // to false.
  iterative_mode = false;
}

void
MFEMGeometricMultigridSolver::MGProxy::SetMG(mfem::GeometricMultigrid & mg)
{
  _mg = &mg;
  height = mg.Height();
  width = mg.Width();
}

void
MFEMGeometricMultigridSolver::MGProxy::SetOperator(const mfem::Operator & op)
{
  _owner.BuildMultigrid(op);
}

void
MFEMGeometricMultigridSolver::MGProxy::Mult(const mfem::Vector & x, mfem::Vector & y) const
{
  mooseAssert(_mg, "MGProxy: GeometricMultigrid not yet built");
  _mg->Mult(x, y);
}

InputParameters
MFEMGeometricMultigridSolver::validParams()
{
  InputParameters params = Moose::MFEM::LinearSolverBase::validParams();
  params.addClassDescription(
      "Geometric (p-)multigrid preconditioner backed by mfem::GeometricMultigrid. "
      "Requires a linear equation system, an MFEMFESpaceHierarchy, and per-level smoother "
      "objects.");

  params.addRequiredParam<std::string>("variable",
                                       "Name of the trial variable this preconditioner acts on.");
  params.addRequiredParam<std::vector<MFEMSolverName>>(
      "smoothers",
      "Names of LinearSolverBase objects used as smoothers on levels 1 to N-1, one per level, "
      "ordered coarse-to-fine. Each level needs its own solver object, distinct from the "
      "coarse solver.");
  params.addRequiredParam<MFEMSolverName>(
      "coarse_solver", "Name of the LinearSolverBase used on the coarsest level.");
  params.addParam<std::vector<std::string>>(
      "assembly_levels",
      {"legacy"},
      "Assembly level for each level in the hierarchy. Valid values: 'legacy', 'full', "
      "'element', 'partial', 'none'. May have length 1 (used on all N levels) or N.");
  return params;
}

MFEMGeometricMultigridSolver::MFEMGeometricMultigridSolver(const InputParameters & parameters)
  : Moose::MFEM::LinearSolverBase(parameters),
    _var_name(getParam<std::string>("variable")),
    _smoother_names(getParam<std::vector<MFEMSolverName>>("smoothers")),
    _coarse_solver_name(getParam<MFEMSolverName>("coarse_solver"))
{
  auto & problem = getMFEMProblem();

  if (_equation_system->IsEigen() || _equation_system->IsComplex())
    mooseError("GeometricMultigridSolver '", name(), "': requires a real, non-eigen eq. system");

  // Co-own the hierarchy so it outlives this solver.
  if (auto * hierarchy_name = problem.getMFEMObject<MFEMVariable>("MooseVariableBase", _var_name)
                                  .queryParam<std::string>("fespace_hierarchy"))
    _hierarchy = problem.getProblemData().fespace_hierarchies.GetShared(*hierarchy_name);
  else
    paramError("variable", "must be associated with an MFEMFESpaceHierarchy.");

  // Parse assembly levels, optionally expanding a single input value to all levels.
  const int N = _hierarchy->GetNumLevels();
  mooseAssert(N, "Malformed MFEMFESpaceHierarchy w/ no levels");
  const auto & asm_strs = getParam<std::vector<std::string>>("assembly_levels");
  const int n_asm = asm_strs.size();
  if (n_asm != 1 && n_asm != N)
    paramError(
        "assembly_levels", "must have length 1 or N = ", N, " (total levels), got ", n_asm, ".");

  _assembly_levels.resize(N);
  for (const auto i : make_range(N))
    _assembly_levels[i] = ParseAssemblyLevel(n_asm == 1 ? asm_strs[0] : asm_strs[i]);

  // A solver is set up for the operator of one level, so each level needs its own solver object.
  const int n_smooth = _smoother_names.size();
  if (n_smooth != N - 1)
    paramError("smoothers",
               "must have one entry per level above the coarsest (N-1 = ",
               N - 1,
               "), got ",
               n_smooth,
               ", because each level needs its own solver object.");
  std::set<std::string> level_solver_names = {_coarse_solver_name};
  for (const auto & smoother_name : _smoother_names)
    if (!level_solver_names.insert(smoother_name).second)
      paramError("smoothers",
                 "names solver '",
                 smoother_name,
                 "' for more than one level, but each level needs its own solver object.");

  ConstructSolver();
}

void
MFEMGeometricMultigridSolver::ConstructSolver()
{
  _mg.reset();
  _level_ops.clear();
  _level_tdofs.clear();
  _level_blfs.clear();

  auto proxy = std::make_unique<MGProxy>(*this);
  _mg_proxy = proxy.get();
  _solver = std::move(proxy);
}

mfem::AssemblyLevel
MFEMGeometricMultigridSolver::ParseAssemblyLevel(const std::string & s) const
{
  static MooseEnum assembly_levels("legacy full element partial none", "legacy");
  return (assembly_levels = s).getEnum<mfem::AssemblyLevel>();
}

void
MFEMGeometricMultigridSolver::SetOperatorImpl(const mfem::Operator & op)
{
  BuildMultigrid(op);
}

void
MFEMGeometricMultigridSolver::BuildMultigrid(const mfem::Operator & op)
{
  auto & problem = getMFEMProblem();

  if (_equation_system->IsNonlinear() || _equation_system->IsMultivariate() ||
      _equation_system->HasGlobalScalarVariables())
    mooseError("GeometricMultigridSolver '", name(), "': requires a univariate, linear eq. system");

  const int N = _hierarchy->GetNumLevels();
  const int finest_level = _hierarchy->GetFinestLevelIndex();

  auto get_smoother = [&](int level) -> Moose::MFEM::LinearSolverBase &
  {
    const auto & sname = (level == 0) ? _coarse_solver_name : _smoother_names[level - 1];
    return problem.getMFEMObject<Moose::MFEM::LinearSolverBase>("Moose::MFEM::SolverBase", sname);
  };

  // mfem::GeometricMultigrid eliminates essential dofs by boundary attribute on every
  // level, so it would precondition an operator in which constrained subdomain dofs
  // are still free.
  if (_equation_system->HasEssentialConstraints(_var_name))
    mooseError("GeometricMultigridSolver '",
               name(),
               "': variable '",
               _var_name,
               "' has essential constraints within subdomains, which geometric multigrid "
               "cannot account for: it eliminates essential degrees of freedom by boundary only.");

  // Obtain essential boundary attribute markers from the equation system.
  mfem::Array<int> & ess_bdr = _equation_system->GetEssentialBoundaryMarkers(_var_name);

  auto & finest_fespace =
      cast_ref<mfem::ParFiniteElementSpace &>(_hierarchy->GetFESpaceAtLevel(finest_level));
  const int finest_size = finest_fespace.GetTrueVSize();
  if (op.Height() != finest_size || op.Width() != finest_size)
    mooseError("GeometricMultigridSolver '",
               name(),
               "': incoming fine operator has size ",
               op.Height(),
               " x ",
               op.Width(),
               ", but the finest hierarchy space has true size ",
               finest_size,
               ".");

  // Build new levels' forms; accumulate before touching _mg / _level_*.
  std::vector<std::shared_ptr<mfem::ParBilinearForm>> new_blfs;
  std::vector<std::unique_ptr<mfem::OperatorHandle>> new_level_ops;
  new_level_ops.reserve(N - 1);
  std::vector<std::unique_ptr<mfem::Array<int>>> new_level_tdofs;

  auto mg = std::make_unique<mfem::GeometricMultigrid>(*_hierarchy, ess_bdr);
  auto * mg_ptr = mg.get();

  for (const auto level : make_range(N))
  {
    auto & level_fespace =
        cast_ref<mfem::ParFiniteElementSpace &>(_hierarchy->GetFESpaceAtLevel(level));

    // Build level operator.
    mfem::Operator * level_op = nullptr;

    if (level == finest_level)
      level_op = const_cast<mfem::Operator *>(&op);
    else
    {
      auto blf = _equation_system->BuildBilinearFormForFESpace(
          _var_name, level_fespace, _assembly_levels[level]);

      // Compute essential true DoFs for this level. They are kept as long as the level operator,
      // because the constrained operator of a level that is not fully assembled references them
      // instead of copying them.
      auto level_tdofs = std::make_unique<mfem::Array<int>>();
      level_fespace.GetEssentialTrueDofs(ess_bdr, *level_tdofs);

      auto level_op_handle = std::make_unique<mfem::OperatorHandle>();
      blf->FormSystemMatrix(*level_tdofs, *level_op_handle);
      level_op = level_op_handle->Ptr();
      new_level_ops.push_back(std::move(level_op_handle));
      new_level_tdofs.push_back(std::move(level_tdofs));
      new_blfs.push_back(std::move(blf));
    }

    // Configure the smoother / coarse solver with this level's operator.
    // Each smoother's SetOperator() owns full initialization.
    auto & level_smoother = get_smoother(level);
    level_smoother.SetOperator(*level_op);

    mg_ptr->AddLevel(
        level_op, &level_smoother.GetSolver(), /*ownOperator=*/false, /*ownSmoother=*/false);
  }

  // Atomically replace:
  //  1. Old MG freed, dropping raw pointers into level operators.
  //  2. Old operator handles freed before the old essential DoF lists and forms they may
  //     reference.
  //  3. Proxy updated to point at the new MG and level data.
  _mg = std::move(mg);
  _level_ops = std::move(new_level_ops);
  _level_tdofs = std::move(new_level_tdofs);
  _level_blfs = std::move(new_blfs);
  _mg_proxy->SetMG(*_mg);
}
#endif
