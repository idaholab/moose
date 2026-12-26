//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

// moose includes
#include "NonlinearSystem.h"
#include "FEProblem.h"
#include "DisplacedProblem.h"
#include "TimeIntegrator.h"
#include "FiniteDifferencePreconditioner.h"
#include "PetscSupport.h"
#include "ComputeResidualFunctor.h"
#include "ComputeFDResidualFunctor.h"
#include "MooseVariableScalar.h"
#include "MooseTypes.h"
#include "AuxiliarySystem.h"
#include "Console.h"

#include "libmesh/nonlinear_solver.h"
#include "libmesh/petsc_nonlinear_solver.h"
#include "libmesh/sparse_matrix.h"
#include "libmesh/petsc_matrix.h"
#include "libmesh/petsc_vector.h"
#include "libmesh/diagonal_matrix.h"
#include "libmesh/default_coupling.h"
#include "libmesh/petsc_solver_exception.h"

namespace Moose
{
void
compute_jacobian(const NumericVector<Number> & soln,
                 SparseMatrix<Number> & jacobian,
                 NonlinearImplicitSystem & sys)
{
  FEProblemBase * p =
      sys.get_equation_systems().parameters.get<FEProblemBase *>("_fe_problem_base");
  p->computeJacobianSys(sys, soln, jacobian);
  // Until the linear solve starts, PETSc evaluates residuals only to check this Jacobian. The
  // residual object is not a ComputeResidualFunctor if an application replaces it, or if the
  // residual and Jacobian are computed together, where only the coloring setup calls this function.
  if (auto * const residual_functor =
          dynamic_cast<ComputeResidualFunctor *>(sys.nonlinear_solver->residual_object))
    residual_functor->jacobianAssembled();
}

PetscErrorCode
pre_linear_solve(KSP /*ksp*/, Vec /*rhs*/, Vec /*solution*/, void * ctx)
{
  static_cast<ComputeResidualFunctor *>(ctx)->linearSolveStarted();
  return PETSC_SUCCESS;
}

void
pre_nonlinear_solve(NonlinearImplicitSystem & sys)
{
  auto * const residual_functor =
      dynamic_cast<ComputeResidualFunctor *>(sys.nonlinear_solver->residual_object);
  if (!residual_functor)
    return;

  // PETSc checks the Jacobian of a nonlinear iteration after the Jacobian callback and before the
  // linear solve, which ends the check. PETSc offers no query for whether it will check, so these
  // are the options of SNESComputeJacobian() in PETSc 3.26 that evaluate residuals for a check;
  // the residuals of a check that is not listed are computed as nonlinear residuals.
  SNES snes = cast_ref<libMesh::PetscNonlinearSolver<Number> &>(*sys.nonlinear_solver).snes();
  PetscOptions options;
  const char * prefix;
  LibmeshPetscCallA(sys.comm().get(), PetscObjectGetOptions((PetscObject)snes, &options));
  LibmeshPetscCallA(sys.comm().get(), SNESGetOptionsPrefix(snes, &prefix));
  bool jacobian_checks = false;
  for (const char * option : {"-snes_test_jacobian",
                              "-snes_compare_explicit",
                              "-snes_compare_explicit_draw",
                              "-snes_compare_explicit_draw_contour",
                              "-snes_compare_coloring",
                              "-snes_compare_coloring_display",
                              "-snes_compare_coloring_draw",
                              "-snes_compare_coloring_draw_contour",
                              "-snes_compare_coloring_threshold"})
  {
    PetscBool set;
    LibmeshPetscCallA(sys.comm().get(), PetscOptionsHasName(options, prefix, option, &set));
    jacobian_checks = jacobian_checks || set;
  }

  // The SNES of a nonlinear preconditioner calls the same Jacobian callback, but has its own KSP
  PetscBool has_npc;
  LibmeshPetscCallA(sys.comm().get(), SNESHasNPC(snes, &has_npc));
  jacobian_checks = jacobian_checks && !has_npc;

  // This also clears the mark of a Jacobian computed before the solve, such as for coloring
  residual_functor->setJacobianChecks(jacobian_checks);
  if (jacobian_checks)
  {
    KSP ksp;
    LibmeshPetscCallA(sys.comm().get(), SNESGetKSP(snes, &ksp));
    LibmeshPetscCallA(sys.comm().get(), KSPSetPreSolve(ksp, pre_linear_solve, residual_functor));
  }
}

void
compute_bounds(NumericVector<Number> & lower,
               NumericVector<Number> & upper,
               NonlinearImplicitSystem & sys)
{
  FEProblemBase * p =
      sys.get_equation_systems().parameters.get<FEProblemBase *>("_fe_problem_base");
  p->computeBounds(sys, lower, upper);
}

void
compute_nullspace(std::vector<NumericVector<Number> *> & sp, NonlinearImplicitSystem & sys)
{
  FEProblemBase * p =
      sys.get_equation_systems().parameters.get<FEProblemBase *>("_fe_problem_base");
  p->computeNullSpace(sys, sp);
}

void
compute_transpose_nullspace(std::vector<NumericVector<Number> *> & sp,
                            NonlinearImplicitSystem & sys)
{
  FEProblemBase * p =
      sys.get_equation_systems().parameters.get<FEProblemBase *>("_fe_problem_base");
  p->computeTransposeNullSpace(sys, sp);
}

void
compute_nearnullspace(std::vector<NumericVector<Number> *> & sp, NonlinearImplicitSystem & sys)
{
  FEProblemBase * p =
      sys.get_equation_systems().parameters.get<FEProblemBase *>("_fe_problem_base");
  p->computeNearNullSpace(sys, sp);
}

void
compute_postcheck(const NumericVector<Number> & old_soln,
                  NumericVector<Number> & search_direction,
                  NumericVector<Number> & new_soln,
                  bool & changed_search_direction,
                  bool & changed_new_soln,
                  NonlinearImplicitSystem & sys)
{
  FEProblemBase * p =
      sys.get_equation_systems().parameters.get<FEProblemBase *>("_fe_problem_base");
  p->computePostCheck(
      sys, old_soln, search_direction, new_soln, changed_search_direction, changed_new_soln);
}
} // namespace Moose

NonlinearSystem::NonlinearSystem(FEProblemBase & fe_problem, const std::string & name)
  : NonlinearSystemBase(
        fe_problem, fe_problem.es().add_system<NonlinearImplicitSystem>(name), name),
    _nl_implicit_sys(fe_problem.es().get_system<NonlinearImplicitSystem>(name)),
    _nl_residual_functor(_fe_problem),
    _fd_residual_functor(_fe_problem),
    _resid_and_jac_functor(_fe_problem),
    _use_coloring_finite_difference(false)
{
  nonlinearSolver()->residual_object = &_nl_residual_functor;
  nonlinearSolver()->jacobian = Moose::compute_jacobian;
  nonlinearSolver()->user_presolve = Moose::pre_nonlinear_solve;
  nonlinearSolver()->bounds = Moose::compute_bounds;
  nonlinearSolver()->nullspace = Moose::compute_nullspace;
  nonlinearSolver()->transpose_nullspace = Moose::compute_transpose_nullspace;
  nonlinearSolver()->nearnullspace = Moose::compute_nearnullspace;

  libMesh::PetscNonlinearSolver<Real> * petsc_solver =
      cast_ptr<libMesh::PetscNonlinearSolver<Real> *>(_nl_implicit_sys.nonlinear_solver.get());
  if (petsc_solver)
  {
    petsc_solver->set_residual_zero_out(false);
    petsc_solver->set_jacobian_zero_out(false);
    petsc_solver->use_default_monitor(false);
  }
}

NonlinearSystem::~NonlinearSystem() {}

void
NonlinearSystem::potentiallySetupFiniteDifferencing()
{
  if (_use_finite_differenced_preconditioner)
  {
    _nl_implicit_sys.nonlinear_solver->fd_residual_object = &_fd_residual_functor;
    setupFiniteDifferencedPreconditioner();
  }

  libMesh::PetscNonlinearSolver<Real> & solver =
      cast_ref<libMesh::PetscNonlinearSolver<Real> &>(*_nl_implicit_sys.nonlinear_solver);
  solver.mffd_residual_object = &_fd_residual_functor;

  solver.set_snesmf_reuse_base(_fe_problem.useSNESMFReuseBase());

#ifdef MOOSE_ENABLE_KOKKOS_GPU
  // GPU atomic adds sum in a run-dependent order, so the residual is not reproducible. This
  // disables only the libMesh debug check of the reused base vector.
  if (_fe_problem.hasKokkosResidualObjects())
    solver.set_reproducible_residual(false);
#endif
}

void
NonlinearSystem::solve()
{
  // Only attach the postcheck function to the solver if we actually
  // have dampers or if the FEProblemBase needs to update the solution,
  // which is also done during the linesearch postcheck.  It doesn't
  // hurt to do this multiple times, it is just setting a pointer.
  if (_fe_problem.hasDampers() || _fe_problem.shouldUpdateSolution() ||
      _fe_problem.needsPreviousNewtonIteration())
    _nl_implicit_sys.nonlinear_solver->postcheck = Moose::compute_postcheck;

  if (shouldEvaluatePreSMOResidual())
  {
    TIME_SECTION("nlPreSMOResidual", 3, "Computing Pre-SMO Residual");
    // Calculate the pre-SMO residual for use in the convergence criterion.
    _computing_pre_smo_residual = true;
    _fe_problem.computeResidualSys(_nl_implicit_sys, *_current_solution, *_nl_implicit_sys.rhs);
    _computing_pre_smo_residual = false;
    _nl_implicit_sys.rhs->close();
    _pre_smo_residual = _nl_implicit_sys.rhs->l2_norm();
    _console << " * Nonlinear |R| = "
             << Console::outputNorm(std::numeric_limits<Real>::max(), _pre_smo_residual)
             << " (Before preset BCs, predictors, correctors, and constraints)\n";
    _console << std::flush;
  }

  const bool presolve_succeeded = preSolve();
  if (!presolve_succeeded)
    return;

  potentiallySetupFiniteDifferencing();

  const bool time_integrator_solve = std::any_of(_time_integrators.begin(),
                                                 _time_integrators.end(),
                                                 [](auto & ti) { return ti->overridesSolve(); });
  if (time_integrator_solve)
    mooseAssert(_time_integrators.size() == 1,
                "If solve is overridden, then there must be only one time integrator");

  if (time_integrator_solve)
    _time_integrators.front()->solve();
  else
    system().solve();

  for (auto & ti : _time_integrators)
  {
    if (!ti->overridesSolve())
      ti->setNumIterationsLastSolve();
    ti->postSolve();
  }

  if (!_time_integrators.empty())
  {
    _n_iters = _time_integrators.front()->getNumNonlinearIterations();
    _n_linear_iters = _time_integrators.front()->getNumLinearIterations();
  }
  else
  {
    _n_iters = _nl_implicit_sys.n_nonlinear_iterations();
    _n_linear_iters = _nl_implicit_sys.nonlinear_solver->get_total_linear_iterations();
  }

  // store info about the solve
  _final_residual = _nl_implicit_sys.final_nonlinear_residual();

  // determine whether solution invalid occurs in the converged solution
  checkInvalidSolution();

  if (_use_coloring_finite_difference)
    LibmeshPetscCall(MatFDColoringDestroy(&_fdcoloring));
}

void
NonlinearSystem::stopSolve(const ExecFlagType & exec_flag,
                           const std::set<TagID> & vector_tags_to_close)
{
  libMesh::PetscNonlinearSolver<Real> & solver =
      cast_ref<libMesh::PetscNonlinearSolver<Real> &>(*sys().nonlinear_solver);

  if (exec_flag == EXEC_LINEAR || exec_flag == EXEC_POSTCHECK)
  {
    LibmeshPetscCall(SNESSetFunctionDomainError(solver.snes()));

    // Clean up by getting vectors into a valid state for a
    // (possible) subsequent solve.
    closeTaggedVectors(vector_tags_to_close);
  }
  else if (exec_flag == EXEC_NONLINEAR)
    LibmeshPetscCall(SNESSetJacobianDomainError(solver.snes()));
  else
    mooseError("Unsupported execute flag: ", Moose::stringify(exec_flag));
}

void
NonlinearSystem::setupFiniteDifferencedPreconditioner()
{
  std::shared_ptr<FiniteDifferencePreconditioner> fdp =
      std::dynamic_pointer_cast<FiniteDifferencePreconditioner>(_preconditioner);
  if (!fdp)
    mooseError("Did not setup finite difference preconditioner, and please add a preconditioning "
               "block with type = fdp");

  if (fdp->finiteDifferenceType() == "coloring")
  {
    _use_coloring_finite_difference = true;
    setupColoringFiniteDifferencedPreconditioner();
  }

  else if (fdp->finiteDifferenceType() == "standard")
  {
    _use_coloring_finite_difference = false;
    setupStandardFiniteDifferencedPreconditioner();
  }
  else
    mooseError("Unknown finite difference type");
}

void
NonlinearSystem::setupStandardFiniteDifferencedPreconditioner()
{
  // Make sure that libMesh isn't going to override our preconditioner
  _nl_implicit_sys.nonlinear_solver->jacobian = nullptr;

  libMesh::PetscNonlinearSolver<Number> * petsc_nonlinear_solver =
      cast_ptr<libMesh::PetscNonlinearSolver<Number> *>(_nl_implicit_sys.nonlinear_solver.get());

  PetscMatrix<Number> * petsc_mat =
      cast_ptr<PetscMatrix<Number> *>(&_nl_implicit_sys.get_system_matrix());

  LibmeshPetscCall(SNESSetJacobian(petsc_nonlinear_solver->snes(),
                                   petsc_mat->mat(),
                                   petsc_mat->mat(),
                                   SNESComputeJacobianDefault,
                                   nullptr));
}

void
NonlinearSystem::setupColoringFiniteDifferencedPreconditioner()
{
  // Make sure that libMesh isn't going to override our preconditioner
  _nl_implicit_sys.nonlinear_solver->jacobian = nullptr;

  libMesh::PetscNonlinearSolver<Number> & petsc_nonlinear_solver =
      dynamic_cast<libMesh::PetscNonlinearSolver<Number> &>(*_nl_implicit_sys.nonlinear_solver);

  // Pointer to underlying PetscMatrix type
  PetscMatrix<Number> * petsc_mat =
      dynamic_cast<PetscMatrix<Number> *>(&_nl_implicit_sys.get_system_matrix());

  Moose::compute_jacobian(*_nl_implicit_sys.current_local_solution, *petsc_mat, _nl_implicit_sys);

  if (!petsc_mat)
    mooseError("Could not convert to Petsc matrix.");

  petsc_mat->close();

  ISColoring iscoloring;

  // PETSc 3.5.x
  MatColoring matcoloring;
  LibmeshPetscCallA(_communicator.get(), MatColoringCreate(petsc_mat->mat(), &matcoloring));
  LibmeshPetscCallA(_communicator.get(), MatColoringSetType(matcoloring, MATCOLORINGLF));
  LibmeshPetscCallA(_communicator.get(), MatColoringSetFromOptions(matcoloring));
  LibmeshPetscCallA(_communicator.get(), MatColoringApply(matcoloring, &iscoloring));
  LibmeshPetscCallA(_communicator.get(), MatColoringDestroy(&matcoloring));

  LibmeshPetscCallA(_communicator.get(),
                    MatFDColoringCreate(petsc_mat->mat(), iscoloring, &_fdcoloring));
  LibmeshPetscCallA(_communicator.get(), MatFDColoringSetFromOptions(_fdcoloring));
  // clang-format off
#if PETSC_VERSION_LESS_THAN(3, 24, 0)
  LibmeshPetscCallA(_communicator.get(),
                    MatFDColoringSetFunction(_fdcoloring,
                                             (PetscErrorCode(*)(void))(void (*)(void))
                                             &libMesh::libmesh_petsc_snes_fd_residual,
                                             &petsc_nonlinear_solver));
#else
  LibmeshPetscCallA(_communicator.get(),
                    MatFDColoringSetFunction(_fdcoloring,
                                             (MatFDColoringFn*)
                                             &libMesh::libmesh_petsc_snes_fd_residual,
                                             &petsc_nonlinear_solver));
#endif
  // clang-format on
  LibmeshPetscCallA(_communicator.get(),
                    MatFDColoringSetUp(petsc_mat->mat(), iscoloring, _fdcoloring));
  LibmeshPetscCallA(_communicator.get(),
                    SNESSetJacobian(petsc_nonlinear_solver.snes(),
                                    petsc_mat->mat(),
                                    petsc_mat->mat(),
                                    SNESComputeJacobianDefaultColor,
                                    _fdcoloring));
  // PETSc >=3.3.0
  LibmeshPetscCallA(_communicator.get(), ISColoringDestroy(&iscoloring));
}

bool
NonlinearSystem::converged()
{
  if (_fe_problem.hasException() || _fe_problem.getFailNextNonlinearConvergenceCheck())
    return false;
  // When not computing the residual (for example at the beginning of a time step),
  // we may be in the process of counting invalid solution warnings, so the call to
  // acceptInvalidSolution() would fail due to lack of parallel synchronization
  // TODO: think of a better solution
  if (_app.solutionInvalidity().hasSynced() && !_fe_problem.acceptInvalidSolution())
  {
    mooseWarning("The solution is not converged due to the solution being invalid.");
    return false;
  }
  return _nl_implicit_sys.nonlinear_solver->converged;
}

void
NonlinearSystem::attachPreconditioner(Preconditioner<Number> * preconditioner)
{
  nonlinearSolver()->attach_preconditioner(preconditioner);
}

void
NonlinearSystem::computeScalingJacobian()
{
#ifdef MOOSE_KOKKOS_ENABLED
  // The Kokkos assembler writes Jacobian contributions directly into the underlying PETSc
  // Mat (see Moose::Kokkos::Matrix::create), which requires the matrix to be a
  // PetscMatrix rather than the DiagonalMatrix/LumpedMassMatrix used to store scaling
  // factors.
  if (_fe_problem.hasKokkosResidualObjects())
  {
    // Assemble the Jacobian into the system libMesh matrix, which is a PetscMatrix, so that the
    // Kokkos kernels can write directly into its Mat.
    auto & jacobian = _nl_implicit_sys.get_system_matrix();
    _fe_problem.computeJacobianSys(_nl_implicit_sys, *_current_solution, jacobian);

    auto & petsc_matrix = cast_ref<PetscMatrix<Number> &>(jacobian);

    // Create the Petsc reduction vector with the layout of the matrix so that extracting the
    // reduction values matches the matrix's vector type on device or host.
    Vec scaling_vec = nullptr;
    LibmeshPetscCall(MatCreateVecs(petsc_matrix.mat(), nullptr, &scaling_vec));

    {
      libMesh::PetscVector<Number> scaling_vector(scaling_vec, this->comm());

      // For off-diagonal scaling, sum the absolute values of the assembled matrix entries.
      // The host LumpedMassMatrix instead takes the absolute value of each element contribution
      // before assembling it. The results differ if contributions from local element matrices to
      // the same global matrix entry cancel because they have opposite signs. MatGetDiagonal runs
      // on the device for Kokkos matrices, but MatGetRowSumAbs currently synchronizes the matrix
      // data to the host.
      if (_off_diagonals_in_auto_scaling)
        LibmeshPetscCall(MatGetRowSumAbs(petsc_matrix.mat(), scaling_vec));
      else
        LibmeshPetscCall(MatGetDiagonal(petsc_matrix.mat(), scaling_vec));

      *_scaling_matrix = scaling_vector;
      _scaling_matrix->close();
    }

    LibmeshPetscCall(VecDestroy(&scaling_vec));
    return;
  }
#endif

  _fe_problem.computeJacobianSys(_nl_implicit_sys, *_current_solution, *_scaling_matrix);
}

void
NonlinearSystem::computeScalingResidual()
{
  _fe_problem.computeResidualSys(_nl_implicit_sys, *_current_solution, RHS());
}

SNES
NonlinearSystem::getSNES()
{
  libMesh::PetscNonlinearSolver<Number> * petsc_solver =
      dynamic_cast<libMesh::PetscNonlinearSolver<Number> *>(nonlinearSolver());

  if (petsc_solver)
  {
    const char * snes_prefix = nullptr;
    std::string snes_prefix_str;
    if (system().prefix_with_name())
    {
      snes_prefix_str = system().prefix();
      snes_prefix = snes_prefix_str.c_str();
    }
    return petsc_solver->snes(snes_prefix);
  }
  else
    mooseError("It is not a petsc nonlinear solver");
}

void
NonlinearSystem::residualAndJacobianTogether()
{
  if (_fe_problem.solverParams(number())._type == Moose::ST_JFNK)
    mooseError(
        "Evaluting the residual and Jacobian together does not make sense for a JFNK solve type in "
        "which only function evaluations are required, e.g. there is no need to form a matrix");

  nonlinearSolver()->residual_object = nullptr;
  nonlinearSolver()->jacobian = nullptr;
  nonlinearSolver()->residual_and_jacobian_object = &_resid_and_jac_functor;
}
