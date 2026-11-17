//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "LinearAssemblySegregatedSolve.h"
#include "FEProblem.h"
#include "SegregatedSolverUtils.h"
#include "LinearSystem.h"
#include "Executioner.h"

InputParameters
LinearAssemblySegregatedSolve::validParams()
{
  InputParameters params = emptyInputParameters();
  params.addRequiredParam<UserObjectName>("rhie_chow_user_object", "The rhie-chow user-object");

  /*
   * The names of the different systems in the segregated solver
   */
  params.addRequiredParam<std::vector<SolverSystemName>>(
      "momentum_systems", "The solver system(s) for the momentum equation(s).");
  params.addRequiredParam<SolverSystemName>("pressure_system",
                                            "The solver system for the pressure equation.");
  params.addParam<SolverSystemName>("energy_system", "The solver system for the energy equation.");
  params.addParam<SolverSystemName>("solid_energy_system",
                                    "The solver system for the solid energy equation.");
  params.addParam<std::vector<SolverSystemName>>(
      "passive_scalar_systems", {}, "The solver system for each scalar advection equation.");
  params.addParam<std::vector<SolverSystemName>>(
      "pm_radiation_systems",
      {},
      "The solver system for each participating media radiation equation.");
  params.addParam<std::vector<SolverSystemName>>(
      "turbulence_systems", {}, "The solver system for each surrogate turbulence equation.");

  /*
   * Parameters to control the solution of the momentum equation
   */

  params.addRangeCheckedParam<Real>(
      "momentum_equation_relaxation",
      1.0,
      "0.0<momentum_equation_relaxation<=1.0",
      "The relaxation which should be used for the momentum equation. (=1 for no relaxation, "
      "diagonal dominance will still be enforced)");

  params.addParam<MultiMooseEnum>("momentum_petsc_options",
                                  Moose::PetscSupport::getCommonPetscFlags(),
                                  "Singleton PETSc options for the momentum equation");
  params.addParam<MultiMooseEnum>("momentum_petsc_options_iname",
                                  Moose::PetscSupport::getCommonPetscKeys(),
                                  "Names of PETSc name/value pairs for the momentum equation");
  params.addParam<std::vector<std::string>>(
      "momentum_petsc_options_value",
      "Values of PETSc name/value pairs (must correspond with \"petsc_options_iname\" for the "
      "momentum equation");

  params.addRangeCheckedParam<std::vector<Real>>(
      "momentum_absolute_tolerance",
      {1e-5},
      "0.0<momentum_absolute_tolerance",
      "The absolute tolerance(s) on the normalized residual(s) of the momentum equation(s). "
      "If a single value is provided it is applied to all momentum components.");

  params.addRangeCheckedParam<Real>("momentum_l_tol",
                                    1e-5,
                                    "0.0<=momentum_l_tol & momentum_l_tol<1.0",
                                    "The relative tolerance on the normalized residual in the "
                                    "linear solver of the momentum equation.");
  params.addRangeCheckedParam<Real>("momentum_l_abs_tol",
                                    1e-50,
                                    "0.0<momentum_l_abs_tol",
                                    "The absolute tolerance on the normalized residual in the "
                                    "linear solver of the momentum equation.");
  params.addParam<unsigned int>(
      "momentum_l_max_its",
      10000,
      "The maximum allowed iterations in the linear solver of the momentum equation.");

  params.addParamNamesToGroup(
      "momentum_equation_relaxation momentum_petsc_options momentum_petsc_options_iname "
      "momentum_petsc_options_value momentum_absolute_tolerance "
      "momentum_l_tol momentum_l_abs_tol momentum_l_max_its momentum_systems",
      "Momentum Equation");

  /*
   * Parameters to control the solution of the pressure equation
   */
  params.addRangeCheckedParam<Real>(
      "pressure_variable_relaxation",
      1.0,
      "0.0<pressure_variable_relaxation<=1.0",
      "The relaxation which should be used for the pressure variable (=1 for no relaxation).");

  params.addParam<MultiMooseEnum>("pressure_petsc_options",
                                  Moose::PetscSupport::getCommonPetscFlags(),
                                  "Singleton PETSc options for the pressure equation");
  params.addParam<MultiMooseEnum>("pressure_petsc_options_iname",
                                  Moose::PetscSupport::getCommonPetscKeys(),
                                  "Names of PETSc name/value pairs for the pressure equation");
  params.addParam<std::vector<std::string>>(
      "pressure_petsc_options_value",
      "Values of PETSc name/value pairs (must correspond with \"petsc_options_iname\" for the "
      "pressure equation");

  params.addRangeCheckedParam<Real>(
      "pressure_absolute_tolerance",
      1e-5,
      "0.0<pressure_absolute_tolerance",
      "The absolute tolerance on the normalized residual of the pressure equation.");

  params.addRangeCheckedParam<Real>("pressure_l_tol",
                                    1e-5,
                                    "0.0<=pressure_l_tol & pressure_l_tol<1.0",
                                    "The relative tolerance on the normalized residual in the "
                                    "linear solver of the pressure equation.");
  params.addRangeCheckedParam<Real>("pressure_l_abs_tol",
                                    1e-10,
                                    "0.0<pressure_l_abs_tol",
                                    "The absolute tolerance on the normalized residual in the "
                                    "linear solver of the pressure equation.");
  params.addParam<unsigned int>(
      "pressure_l_max_its",
      10000,
      "The maximum allowed iterations in the linear solver of the pressure equation.");

  params.addParamNamesToGroup(
      "pressure_variable_relaxation pressure_petsc_options pressure_petsc_options_iname "
      "pressure_petsc_options_value pressure_absolute_tolerance "
      "pressure_l_tol pressure_l_abs_tol pressure_l_max_its pressure_system",
      "Pressure Equation");

  /*
   * Pressure pin parameters for enclosed flows
   */

  params.addParam<bool>(
      "pin_pressure", false, "If the pressure field needs to be pinned at a point.");
  params.addParam<Real>(
      "pressure_pin_value", 0.0, "The value which needs to be enforced for the pressure.");
  params.addParam<Point>("pressure_pin_point", "The point where the pressure needs to be pinned.");

  params.addParamNamesToGroup("pin_pressure pressure_pin_value pressure_pin_point", "Pressure Pin");

  params.addParam<bool>(
      "print_fields",
      false,
      "Use this to print the coupling and solution fields and matrices throughout the iteration.");

  /*
   * Parameters to control the solution of the energy equation
   */

  params.addRangeCheckedParam<Real>(
      "energy_equation_relaxation",
      1.0,
      "0.0<energy_equation_relaxation<=1.0",
      "The relaxation which should be used for the energy equation. (=1 for no relaxation, "
      "diagonal dominance will still be enforced)");

  params.addParam<MultiMooseEnum>("energy_petsc_options",
                                  Moose::PetscSupport::getCommonPetscFlags(),
                                  "Singleton PETSc options for the energy equation");
  params.addParam<MultiMooseEnum>("energy_petsc_options_iname",
                                  Moose::PetscSupport::getCommonPetscKeys(),
                                  "Names of PETSc name/value pairs for the energy equation");
  params.addParam<std::vector<std::string>>(
      "energy_petsc_options_value",
      "Values of PETSc name/value pairs (must correspond with \"petsc_options_iname\" for the "
      "energy equation");

  params.addRangeCheckedParam<Real>(
      "energy_absolute_tolerance",
      1e-5,
      "0.0<energy_absolute_tolerance",
      "The absolute tolerance on the normalized residual of the energy equation.");

  params.addRangeCheckedParam<Real>("energy_l_tol",
                                    1e-5,
                                    "0.0<=energy_l_tol & energy_l_tol<1.0",
                                    "The relative tolerance on the normalized residual in the "
                                    "linear solver of the energy equation.");
  params.addRangeCheckedParam<Real>("energy_l_abs_tol",
                                    1e-10,
                                    "0.0<energy_l_abs_tol",
                                    "The absolute tolerance on the normalized residual in the "
                                    "linear solver of the energy equation.");
  params.addRangeCheckedParam<Real>(
      "energy_field_relaxation",
      1.0,
      "0.0<energy_field_relaxation<=1.0",
      "The relaxation which should be used for the energy field. (=1 for no relaxation, "
      "diagonal dominance will still be enforced)");

  params.addRangeCheckedParam<unsigned int>(
      "energy_l_max_its",
      10000,
      "0<energy_l_max_its",
      "The maximum allowed iterations in the linear solver of the energy equation.");

  params.addParamNamesToGroup(
      "energy_equation_relaxation energy_petsc_options energy_petsc_options_iname "
      "energy_petsc_options_value energy_absolute_tolerance "
      "energy_l_tol energy_l_abs_tol energy_l_max_its",
      "Energy Equation");

  /*
   * Parameters to control the solution of the solid energy equation
   */

  params.addParam<MultiMooseEnum>("solid_energy_petsc_options",
                                  Moose::PetscSupport::getCommonPetscFlags(),
                                  "Singleton PETSc options for the solid energy equation");
  params.addParam<MultiMooseEnum>("solid_energy_petsc_options_iname",
                                  Moose::PetscSupport::getCommonPetscKeys(),
                                  "Names of PETSc name/value pairs for the solid energy equation");
  params.addParam<std::vector<std::string>>(
      "solid_energy_petsc_options_value",
      "Values of PETSc name/value pairs (must correspond with \"petsc_options_iname\" for the "
      "solid energy equation");

  params.addRangeCheckedParam<Real>(
      "solid_energy_absolute_tolerance",
      1e-5,
      "0.0<solid_energy_absolute_tolerance",
      "The absolute tolerance on the normalized residual of the solid energy equation.");

  params.addRangeCheckedParam<Real>("solid_energy_l_tol",
                                    1e-5,
                                    "0.0<=solid_energy_l_tol & solid_energy_l_tol<1.0",
                                    "The relative tolerance on the normalized residual in the "
                                    "linear solver of the solid energy equation.");

  params.addRangeCheckedParam<Real>("solid_energy_l_abs_tol",
                                    1e-10,
                                    "0.0<solid_energy_l_abs_tol",
                                    "The absolute tolerance on the normalized residual in the "
                                    "linear solver of the solid energy equation.");
  params.addRangeCheckedParam<unsigned int>(
      "solid_energy_l_max_its",
      10000,
      "0<solid_energy_l_max_its",
      "The maximum allowed iterations in the linear solver of the solid energy equation.");

  params.addParamNamesToGroup("solid_energy_petsc_options solid_energy_petsc_options_iname "
                              "solid_energy_petsc_options_value solid_energy_absolute_tolerance "
                              "solid_energy_l_tol solid_energy_l_abs_tol solid_energy_l_max_its",
                              "Solid Energy Equation");

  /*
   * Parameters to control the solution of each scalar advection system
   */
  params.addParam<std::vector<Real>>("passive_scalar_equation_relaxation",
                                     std::vector<Real>(),
                                     "The relaxation which should be used for the passive scalar "
                                     "equations. (=1 for no relaxation, "
                                     "diagonal dominance will still be enforced)");

  params.addParam<MultiMooseEnum>("passive_scalar_petsc_options",
                                  Moose::PetscSupport::getCommonPetscFlags(),
                                  "Singleton PETSc options for the passive scalar equation(s)");
  params.addParam<MultiMooseEnum>(
      "passive_scalar_petsc_options_iname",
      Moose::PetscSupport::getCommonPetscKeys(),
      "Names of PETSc name/value pairs for the passive scalar equation(s)");
  params.addParam<std::vector<std::string>>(
      "passive_scalar_petsc_options_value",
      "Values of PETSc name/value pairs (must correspond with \"petsc_options_iname\" for the "
      "passive scalar equation(s)");
  params.addParam<std::vector<Real>>(
      "passive_scalar_absolute_tolerance",
      std::vector<Real>(),
      "The absolute tolerance(s) on the normalized residual(s) of the passive scalar equation(s).");
  params.addRangeCheckedParam<Real>("passive_scalar_l_tol",
                                    1e-5,
                                    "0.0<=passive_scalar_l_tol & passive_scalar_l_tol<1.0",
                                    "The relative tolerance on the normalized residual in the "
                                    "linear solver of the passive scalar equation(s).");
  params.addRangeCheckedParam<Real>("passive_scalar_l_abs_tol",
                                    1e-10,
                                    "0.0<passive_scalar_l_abs_tol",
                                    "The absolute tolerance on the normalized residual in the "
                                    "linear solver of the passive scalar equation(s).");
  params.addParam<unsigned int>(
      "passive_scalar_l_max_its",
      10000,
      "The maximum allowed iterations in the linear solver of the turbulence equation.");

  params.addParamNamesToGroup(
      "passive_scalar_systems passive_scalar_equation_relaxation passive_scalar_petsc_options "
      "passive_scalar_petsc_options_iname "
      "passive_scalar_petsc_options_value "
      "passive_scalar_absolute_tolerance "
      "passive_scalar_l_tol passive_scalar_l_abs_tol passive_scalar_l_max_its",
      "Passive Scalars Advection Equation");

  /*
   * Parameters to control the solution of each participating media radiation equation
   */
  params.addParam<std::vector<Real>>(
      "pm_radiation_equation_relaxation",
      std::vector<Real>(),
      "The relaxation which should be used for the participating media radiation "
      "equations. (=1 for no relaxation, "
      "diagonal dominance will still be enforced)");

  params.addParam<MultiMooseEnum>(
      "pm_radiation_petsc_options",
      Moose::PetscSupport::getCommonPetscFlags(),
      "Singleton PETSc options for the participating media radiation equation(s)");
  params.addParam<MultiMooseEnum>(
      "pm_radiation_petsc_options_iname",
      Moose::PetscSupport::getCommonPetscKeys(),
      "Names of PETSc name/value pairs for the participating media radiation equation(s)");
  params.addParam<std::vector<std::string>>(
      "pm_radiation_petsc_options_value",
      "Values of PETSc name/value pairs (must correspond with \"petsc_options_iname\" for the "
      "participating media radiation equation(s)");
  params.addParam<std::vector<Real>>("pm_radiation_absolute_tolerance",
                                     std::vector<Real>(),
                                     "The absolute tolerance(s) on the normalized residual(s) of "
                                     "the participating media radiation equation(s).");
  params.addRangeCheckedParam<Real>(
      "pm_radiation_l_tol",
      1e-5,
      "0.0<=pm_radiation_l_tol & pm_radiation_l_tol<1.0",
      "The relative tolerance on the normalized residual in the "
      "linear solver of the participating media radiation equation(s).");
  params.addRangeCheckedParam<Real>(
      "pm_radiation_l_abs_tol",
      1e-10,
      "0.0<pm_radiation_l_abs_tol",
      "The absolute tolerance on the normalized residual in the "
      "linear solver of the participating media radiation equation(s).");
  params.addParam<unsigned int>("pm_radiation_l_max_its",
                                10000,
                                "The maximum allowed iterations in the linear solver of the "
                                "participating media radiation equation.");

  params.addParamNamesToGroup(
      "pm_radiation_systems pm_radiation_equation_relaxation pm_radiation_petsc_options "
      "pm_radiation_petsc_options_iname "
      "pm_radiation_petsc_options_value "
      "pm_radiation_absolute_tolerance "
      "pm_radiation_l_tol pm_radiation_l_abs_tol pm_radiation_l_max_its",
      "Participating Medium Radiation Equation");

  /*
   * Parameters to control the solution of each turbulence system
   */
  params.addParam<std::vector<Real>>("turbulence_equation_relaxation",
                                     std::vector<Real>(),
                                     "The relaxation which should be used for the turbulence "
                                     "equations. (=1 for no relaxation, "
                                     "diagonal dominance will still be enforced)");

  params.addParam<std::vector<Real>>("turbulence_field_relaxation",
                                     std::vector<Real>(),
                                     "The relaxation which should be used for the turbulence "
                                     "fields.");

  params.addParam<std::vector<Real>>(
      "turbulence_field_min_limit",
      std::vector<Real>(),
      "The lower limit imposed on turbulent quantities. The recommended value for robustness "
      "is 1e-8. This is the imposed default if not set.");

  params.addParam<MultiMooseEnum>("turbulence_petsc_options",
                                  Moose::PetscSupport::getCommonPetscFlags(),
                                  "Singleton PETSc options for the turbulence equation(s)");
  params.addParam<MultiMooseEnum>("turbulence_petsc_options_iname",
                                  Moose::PetscSupport::getCommonPetscKeys(),
                                  "Names of PETSc name/value pairs for the turbulence equation(s)");
  params.addParam<std::vector<std::string>>(
      "turbulence_petsc_options_value",
      "Values of PETSc name/value pairs (must correspond with \"petsc_options_iname\" for the "
      "turbulence equation(s)");
  params.addParam<std::vector<Real>>(
      "turbulence_absolute_tolerance",
      std::vector<Real>(),
      "The absolute tolerance(s) on the normalized residual(s) of the turbulence equation(s).");
  params.addRangeCheckedParam<Real>("turbulence_l_tol",
                                    1e-5,
                                    "0.0<=turbulence_l_tol & turbulence_l_tol<1.0",
                                    "The relative tolerance on the normalized residual in the "
                                    "linear solver of the turbulence equation(s).");
  params.addRangeCheckedParam<Real>("turbulence_l_abs_tol",
                                    1e-10,
                                    "0.0<turbulence_l_abs_tol",
                                    "The absolute tolerance on the normalized residual in the "
                                    "linear solver of the turbulence equation(s).");
  params.addParam<unsigned int>(
      "turbulence_l_max_its",
      10000,
      "The maximum allowed iterations in the linear solver of the turbulence equation.");

  params.addParamNamesToGroup("turbulence_systems "
                              "turbulence_equation_relaxation "
                              "turbulence_field_relaxation "
                              "turbulence_field_min_limit "
                              "turbulence_petsc_options "
                              "turbulence_petsc_options_iname "
                              "turbulence_petsc_options_value "
                              "turbulence_absolute_tolerance "
                              "turbulence_l_tol turbulence_l_abs_tol turbulence_l_max_its",
                              "Turbulence Equations");

  /*
   * SIMPLE iteration control
   */

  params.addRangeCheckedParam<unsigned int>(
      "num_iterations",
      1000,
      "0<num_iterations",
      "The number of momentum-pressure-(other fields) iterations needed.");

  params.addParam<bool>("continue_on_max_its",
                        false,
                        "If solve should continue if maximum number of iterations is hit.");

  params.addParam<std::vector<SolverSystemName>>(
      "active_scalar_systems", {}, "The solver system for each active scalar advection equation.");

  /*
   * Parameters to control the solution of each scalar advection system
   */
  params.addParam<std::vector<Real>>("active_scalar_equation_relaxation",
                                     std::vector<Real>(),
                                     "The relaxation which should be used for the active scalar "
                                     "equations. (=1 for no relaxation, "
                                     "diagonal dominance will still be enforced)");

  params.addParam<MultiMooseEnum>("active_scalar_petsc_options",
                                  Moose::PetscSupport::getCommonPetscFlags(),
                                  "Singleton PETSc options for the active scalar equation(s)");
  params.addParam<MultiMooseEnum>(
      "active_scalar_petsc_options_iname",
      Moose::PetscSupport::getCommonPetscKeys(),
      "Names of PETSc name/value pairs for the active scalar equation(s)");
  params.addParam<std::vector<std::string>>(
      "active_scalar_petsc_options_value",
      "Values of PETSc name/value pairs (must correspond with \"petsc_options_iname\" for the "
      "active scalar equation(s)");
  params.addParam<std::vector<Real>>(
      "active_scalar_absolute_tolerance",
      std::vector<Real>(),
      "The absolute tolerance(s) on the normalized residual(s) of the active scalar equation(s).");
  params.addRangeCheckedParam<Real>("active_scalar_l_tol",
                                    1e-5,
                                    "0.0<=active_scalar_l_tol & active_scalar_l_tol<1.0",
                                    "The relative tolerance on the normalized residual in the "
                                    "linear solver of the active scalar equation(s).");
  params.addRangeCheckedParam<Real>("active_scalar_l_abs_tol",
                                    1e-10,
                                    "0.0<active_scalar_l_abs_tol",
                                    "The absolute tolerance on the normalized residual in the "
                                    "linear solver of the active scalar equation(s).");
  params.addParam<unsigned int>(
      "active_scalar_l_max_its",
      10000,
      "The maximum allowed iterations in the linear solver of the turbulence equation.");

  params.addParamNamesToGroup(
      "active_scalar_systems active_scalar_equation_relaxation active_scalar_petsc_options "
      "active_scalar_petsc_options_iname "
      "active_scalar_petsc_options_value "
      "active_scalar_absolute_tolerance "
      "active_scalar_l_tol active_scalar_l_abs_tol active_scalar_l_max_its",
      "Active Scalars Equations");

  /*
   * Flags to optionally skip solving subsets of the thermal-hydraulics system (useful when
   * recovering a converged solution and only advancing scalar transport for example).
   */
  params.addParam<bool>(
      "should_solve_momentum", true, "Whether we should solve the momentum predictor/corrector.");
  params.addParam<bool>(
      "should_solve_pressure", true, "Whether we should solve the pressure corrector.");
  params.addParam<bool>(
      "should_solve_energy", true, "Whether we should solve the fluid energy equation.");
  params.addParam<bool>(
      "should_solve_solid_energy", true, "Whether we should solve the solid energy equation.");
  params.addParam<bool>("should_solve_turbulence",
                        true,
                        "Whether we should solve the turbulence surrogate equations.");
  params.addParam<bool>(
      "should_solve_passive_scalars", true, "Whether we should solve passive scalar equations.");
  params.addParam<bool>(
      "should_solve_active_scalars", true, "Whether we should solve active scalar equations.");
  params.addParam<bool>(
      "solve_active_scalars_before_flow",
      false,
      "Whether the active scalar equations are solved at the start of each outer iteration, ahead "
      "of the momentum predictor, rather than after the flow has been corrected. Solving them "
      "first is what allows them to be subcycled on their own time step and to carry an explicit "
      "bounded correction, since the flux they are transported by is then held fixed across the "
      "subcycles.");
  params.addRangeCheckedParam<unsigned int>(
      "active_scalar_subcycles",
      1,
      "active_scalar_subcycles>0",
      "Number of subcycles used for the active scalar equations within one time step. Only "
      "available together with 'solve_active_scalars_before_flow', and only meaningful in a "
      "transient, where it reduces the Courant number seen by each individual solve.");
  params.addParamNamesToGroup("solve_active_scalars_before_flow active_scalar_subcycles",
                              "Active scalars");
  params.addParam<bool>("should_solve_pm_radiation",
                        true,
                        "Whether we should solve participating media radiation equations.");
  params.addParamNamesToGroup("should_solve_momentum should_solve_pressure should_solve_energy "
                              "should_solve_solid_energy should_solve_turbulence "
                              "should_solve_passive_scalars should_solve_active_scalars",
                              "Solve control");

  /*
   * Parameter to amortize the (often dominant) pressure preconditioner setup cost. The pressure
   * operator changes slowly between SIMPLE iterations, so its preconditioner can be reused for
   * several iterations rather than rebuilt every solve.
   */
  const std::string recompute_frequency_explanation =
      "The default of 1 rebuilds it on every solve. A value of N rebuilds it once every N solves "
      "and "
      "reuses it in between, which can substantially reduce the solve cost when the "
      "preconditioner setup dominates (e.g. algebraic multigrid). Larger values trade more reuse "
      "for a possibly staler preconditioner (more Krylov iterations); for solves where the "
      "operator changes significantly between linear solves, prefer a smaller value.";
  params.addRangeCheckedParam<unsigned int>(
      "pressure_pc_recompute_frequency",
      1,
      "pressure_pc_recompute_frequency >= 1",
      "How often (in pressure corrector solves) to recompute the pressure preconditioner. " +
          recompute_frequency_explanation);
  params.addParamNamesToGroup("pressure_pc_recompute_frequency", "Pressure Equation");
  // Other preconditioner reuse
  params.addRangeCheckedParam<unsigned int>(
      "momentum_pc_recompute_frequency",
      1,
      "momentum_pc_recompute_frequency >= 1",
      "How often (in SIMPLE iteration solves) to recompute the momentum preconditioner. " +
          recompute_frequency_explanation);
  params.addParamNamesToGroup("momentum_pc_recompute_frequency", "Momentum Equations");
  params.addRangeCheckedParam<unsigned int>(
      "energy_pc_recompute_frequency",
      1,
      "energy_pc_recompute_frequency >= 1",
      "How often (in terms of CHT and SIMPLE iterations) to recompute the preconditioner. " +
          recompute_frequency_explanation);
  params.addParamNamesToGroup("energy_pc_recompute_frequency", "Energy Equation");
  params.addRangeCheckedParam<unsigned int>("solid_energy_pc_recompute_frequency",
                                            1,
                                            "solid_energy_pc_recompute_frequency >= 1",
                                            "How often (in terms of CHT solves nested within "
                                            "SIMPLE solves) to recompute the preconditioner. " +
                                                recompute_frequency_explanation);
  params.addParamNamesToGroup("solid_energy_pc_recompute_frequency", "Solid Energy Equation");
  params.addRangeCheckedParam<unsigned int>(
      "passive_scalar_pc_recompute_frequency",
      1,
      "passive_scalar_pc_recompute_frequency >= 1",
      "How often (in advection solves) to recompute the preconditioner. " +
          recompute_frequency_explanation);
  params.addParamNamesToGroup("passive_scalar_pc_recompute_frequency",
                              "Passive Scalars Advection Equation");
  params.addRangeCheckedParam<unsigned int>(
      "turbulence_pc_recompute_frequency",
      1,
      "turbulence_pc_recompute_frequency >= 1",
      "How often (in advection solves) to recompute the preconditioner. " +
          recompute_frequency_explanation);
  params.addParamNamesToGroup("turbulence_pc_recompute_frequency", "Turbulence Equation");
  params.addRangeCheckedParam<unsigned int>(
      "active_scalar_pc_recompute_frequency",
      1,
      "active_scalar_pc_recompute_frequency >= 1",
      "How often (in advection solves) to recompute the preconditioner. " +
          recompute_frequency_explanation);
  params.addParamNamesToGroup("active_scalar_pc_recompute_frequency", "Active Scalars Equation");

  /*
   * Parameters to control the conjugate heat transfer
   */
  params += NS::FV::CHTHandler::validParams();

  return params;
}

LinearAssemblySegregatedSolve::LinearAssemblySegregatedSolve(Executioner & ex)
  : SolveObject(ex),
    UserObjectInterface(this),
    _momentum_system_names(getParam<std::vector<SolverSystemName>>("momentum_systems")),
    _momentum_l_abs_tol(getParam<Real>("momentum_l_abs_tol")),
    _momentum_equation_relaxation(getParam<Real>("momentum_equation_relaxation")),
    _pressure_system_name(getParam<SolverSystemName>("pressure_system")),
    _pressure_l_abs_tol(getParam<Real>("pressure_l_abs_tol")),
    _pressure_variable_relaxation(getParam<Real>("pressure_variable_relaxation")),
    _pin_pressure(getParam<bool>("pin_pressure")),
    _pressure_pin_value(getParam<Real>("pressure_pin_value")),
    _pressure_pin_dof(libMesh::invalid_uint),
    _has_energy_system(isParamValid("energy_system")),
    _energy_equation_relaxation(getParam<Real>("energy_equation_relaxation")),
    _energy_l_abs_tol(getParam<Real>("energy_l_abs_tol")),
    _energy_field_relaxation(getParam<Real>("energy_field_relaxation")),
    _has_solid_energy_system(_has_energy_system && isParamValid("solid_energy_system")),
    _solid_energy_l_abs_tol(getParam<Real>("solid_energy_l_abs_tol")),
    _passive_scalar_system_names(getParam<std::vector<SolverSystemName>>("passive_scalar_systems")),
    _has_passive_scalar_systems(!_passive_scalar_system_names.empty()),
    _passive_scalar_equation_relaxation(
        getParam<std::vector<Real>>("passive_scalar_equation_relaxation")),
    _passive_scalar_l_abs_tol(getParam<Real>("passive_scalar_l_abs_tol")),
    _pm_radiation_system_names(getParam<std::vector<SolverSystemName>>("pm_radiation_systems")),
    _has_pm_radiation_systems(!_pm_radiation_system_names.empty()),
    _pm_radiation_equation_relaxation(
        getParam<std::vector<Real>>("pm_radiation_equation_relaxation")),
    _pm_radiation_l_abs_tol(getParam<Real>("pm_radiation_l_abs_tol")),
    _turbulence_system_names(getParam<std::vector<SolverSystemName>>("turbulence_systems")),
    _has_turbulence_systems(!_turbulence_system_names.empty()),
    _turbulence_equation_relaxation(getParam<std::vector<Real>>("turbulence_equation_relaxation")),
    _turbulence_field_relaxation(getParam<std::vector<Real>>("turbulence_field_relaxation")),
    _turbulence_field_min_limit(getParam<std::vector<Real>>("turbulence_field_min_limit")),
    _turbulence_l_abs_tol(getParam<Real>("turbulence_l_abs_tol")),
    _momentum_absolute_tolerance(getParam<std::vector<Real>>("momentum_absolute_tolerance")),
    _pressure_absolute_tolerance(getParam<Real>("pressure_absolute_tolerance")),
    _energy_absolute_tolerance(getParam<Real>("energy_absolute_tolerance")),
    _solid_energy_absolute_tolerance(getParam<Real>("solid_energy_absolute_tolerance")),
    _passive_scalar_absolute_tolerance(
        getParam<std::vector<Real>>("passive_scalar_absolute_tolerance")),
    _pm_radiation_absolute_tolerance(
        getParam<std::vector<Real>>("pm_radiation_absolute_tolerance")),
    _turbulence_absolute_tolerance(getParam<std::vector<Real>>("turbulence_absolute_tolerance")),
    _num_iterations(getParam<unsigned int>("num_iterations")),
    _continue_on_max_its(getParam<bool>("continue_on_max_its")),
    _print_fields(getParam<bool>("print_fields")),
    _momentum_pc_recompute_frequency(getParam<unsigned int>("momentum_pc_recompute_frequency")),
    _momentum_pc_solve_counter(0),
    _pressure_sys_number(_problem.linearSysNum(getParam<SolverSystemName>("pressure_system"))),
    _pressure_system(_problem.getLinearSystem(_pressure_sys_number)),
    _pressure_pc_recompute_frequency(getParam<unsigned int>("pressure_pc_recompute_frequency")),
    _pressure_pc_solve_counter(0),
    _energy_sys_number(_has_energy_system
                           ? _problem.linearSysNum(getParam<SolverSystemName>("energy_system"))
                           : libMesh::invalid_uint),
    _energy_system(_has_energy_system ? &_problem.getLinearSystem(_energy_sys_number) : nullptr),
    _energy_pc_recompute_frequency(getParam<unsigned int>("energy_pc_recompute_frequency")),
    _energy_pc_solve_counter(0),
    _solid_energy_sys_number(
        _has_solid_energy_system
            ? _problem.linearSysNum(getParam<SolverSystemName>("solid_energy_system"))
            : libMesh::invalid_uint),
    _solid_energy_system(
        _has_solid_energy_system ? &_problem.getLinearSystem(_solid_energy_sys_number) : nullptr),
    _solid_energy_pc_recompute_frequency(
        getParam<unsigned int>("solid_energy_pc_recompute_frequency")),
    _solid_energy_pc_solve_counter(0),
    _passive_scalar_pc_recompute_frequency(
        getParam<unsigned int>("passive_scalar_pc_recompute_frequency")),
    _passive_scalar_pc_solve_counter(0),
    _turbulence_pc_recompute_frequency(getParam<unsigned int>("turbulence_pc_recompute_frequency")),
    _turbulence_pc_solve_counter(0),
    _should_solve_momentum(getParam<bool>("should_solve_momentum")),
    _should_solve_pressure(getParam<bool>("should_solve_pressure")),
    _should_solve_energy(getParam<bool>("should_solve_energy")),
    _should_solve_solid_energy(getParam<bool>("should_solve_solid_energy")),
    _should_solve_turbulence(getParam<bool>("should_solve_turbulence")),
    _should_solve_passive_scalars(getParam<bool>("should_solve_passive_scalars")),
    _should_solve_active_scalars(getParam<bool>("should_solve_active_scalars")),
    _should_solve_pm_radiation(getParam<bool>("should_solve_pm_radiation")),
    _solve_active_scalars_before_flow(getParam<bool>("solve_active_scalars_before_flow")),
    _active_scalar_subcycles(getParam<unsigned int>("active_scalar_subcycles")),
    _active_scalar_system_names(getParam<std::vector<SolverSystemName>>("active_scalar_systems")),
    _has_active_scalar_systems(!_active_scalar_system_names.empty()),
    _active_scalar_equation_relaxation(
        getParam<std::vector<Real>>("active_scalar_equation_relaxation")),
    _active_scalar_l_abs_tol(getParam<Real>("active_scalar_l_abs_tol")),
    _active_scalar_absolute_tolerance(
        getParam<std::vector<Real>>("active_scalar_absolute_tolerance")),
    _active_scalar_pc_recompute_frequency(
        getParam<unsigned int>("active_scalar_pc_recompute_frequency")),
    _active_scalar_pc_solve_counter(0),
    _cht(ex.parameters())
{
  // The momentum absolute tolerances must either be given as a single value
  // (applied to all components) or one value per momentum component.
  if (!_momentum_absolute_tolerance.empty() && _momentum_absolute_tolerance.size() != 1 &&
      _momentum_absolute_tolerance.size() != _momentum_system_names.size())
    paramError("momentum_absolute_tolerance",
               "The number of momentum absolute tolerances must be one or match the number of "
               "momentum systems.");

  const auto & momentum_petsc_options = getParam<MultiMooseEnum>("momentum_petsc_options");
  const auto & momentum_petsc_pair_options = getParam<MooseEnumItem, std::string>(
      "momentum_petsc_options_iname", "momentum_petsc_options_value");
  Moose::PetscSupport::addPetscFlagsToPetscOptions(
      momentum_petsc_options, "", *this, _momentum_petsc_options);
  Moose::PetscSupport::addPetscPairsToPetscOptions(
      momentum_petsc_pair_options, _problem.mesh().dimension(), "", *this, _momentum_petsc_options);

  _momentum_linear_control.real_valued_data["rel_tol"] = getParam<Real>("momentum_l_tol");
  _momentum_linear_control.real_valued_data["abs_tol"] = getParam<Real>("momentum_l_abs_tol");
  _momentum_linear_control.int_valued_data["max_its"] =
      getParam<unsigned int>("momentum_l_max_its");

  const auto & pressure_petsc_options = getParam<MultiMooseEnum>("pressure_petsc_options");
  const auto & pressure_petsc_pair_options = getParam<MooseEnumItem, std::string>(
      "pressure_petsc_options_iname", "pressure_petsc_options_value");
  Moose::PetscSupport::addPetscFlagsToPetscOptions(
      pressure_petsc_options, "", *this, _pressure_petsc_options);
  Moose::PetscSupport::addPetscPairsToPetscOptions(
      pressure_petsc_pair_options, _problem.mesh().dimension(), "", *this, _pressure_petsc_options);

  _pressure_linear_control.real_valued_data["rel_tol"] = getParam<Real>("pressure_l_tol");
  _pressure_linear_control.real_valued_data["abs_tol"] = getParam<Real>("pressure_l_abs_tol");
  _pressure_linear_control.int_valued_data["max_its"] =
      getParam<unsigned int>("pressure_l_max_its");

  if (_has_energy_system)
  {
    const auto & energy_petsc_options = getParam<MultiMooseEnum>("energy_petsc_options");
    const auto & energy_petsc_pair_options = getParam<MooseEnumItem, std::string>(
        "energy_petsc_options_iname", "energy_petsc_options_value");
    Moose::PetscSupport::addPetscFlagsToPetscOptions(
        energy_petsc_options, "", *this, _energy_petsc_options);
    Moose::PetscSupport::addPetscPairsToPetscOptions(
        energy_petsc_pair_options, _problem.mesh().dimension(), "", *this, _energy_petsc_options);

    _energy_linear_control.real_valued_data["rel_tol"] = getParam<Real>("energy_l_tol");
    _energy_linear_control.real_valued_data["abs_tol"] = getParam<Real>("energy_l_abs_tol");
    _energy_linear_control.int_valued_data["max_its"] = getParam<unsigned int>("energy_l_max_its");
  }
  else
    checkDependentParameterError("energy_system",
                                 {"energy_petsc_options",
                                  "energy_petsc_options_iname",
                                  "energy_petsc_options_value",
                                  "energy_l_tol",
                                  "energy_l_abs_tol",
                                  "energy_l_max_its",
                                  "energy_absolute_tolerance",
                                  "energy_equation_relaxation"},
                                 false);

  if (_has_solid_energy_system)
  {
    const auto & solid_energy_petsc_options =
        getParam<MultiMooseEnum>("solid_energy_petsc_options");
    const auto & solid_energy_petsc_pair_options = getParam<MooseEnumItem, std::string>(
        "solid_energy_petsc_options_iname", "solid_energy_petsc_options_value");
    Moose::PetscSupport::addPetscFlagsToPetscOptions(
        solid_energy_petsc_options, "", *this, _solid_energy_petsc_options);
    Moose::PetscSupport::addPetscPairsToPetscOptions(solid_energy_petsc_pair_options,
                                                     _problem.mesh().dimension(),
                                                     "",
                                                     *this,
                                                     _solid_energy_petsc_options);

    _solid_energy_linear_control.real_valued_data["rel_tol"] = getParam<Real>("solid_energy_l_tol");
    _solid_energy_linear_control.real_valued_data["abs_tol"] =
        getParam<Real>("solid_energy_l_abs_tol");
    _solid_energy_linear_control.int_valued_data["max_its"] =
        getParam<unsigned int>("solid_energy_l_max_its");
  }
  else
    checkDependentParameterError("solid_energy_system",
                                 {"solid_energy_petsc_options",
                                  "solid_energy_petsc_options_iname",
                                  "solid_energy_petsc_options_value",
                                  "solid_energy_l_tol",
                                  "solid_energy_l_abs_tol",
                                  "solid_energy_l_max_its",
                                  "solid_energy_absolute_tolerance",
                                  "solid_energy_equation_relaxation"},
                                 false);

  // We check for input errors with regards to the participating media radiation equations. At the
  // same time, we set up the corresponding system numbers
  if (_has_pm_radiation_systems)
  {
    if (_pm_radiation_system_names.size() != _pm_radiation_equation_relaxation.size())
      paramError("pm_radiation_equation_relaxation",
                 "The number of equation relaxation parameters does not match the number of "
                 "participating media radiation equations!");
    if (_pm_radiation_system_names.size() != _pm_radiation_absolute_tolerance.size())
      paramError("pm_radiation_absolute_tolerance",
                 "The number of absolute tolerances does not match the number of "
                 "participating media radiation equations!");
  }
  if (_has_pm_radiation_systems)
  {
    const auto & pm_radiation_petsc_options =
        getParam<MultiMooseEnum>("pm_radiation_petsc_options");
    const auto & pm_radiation_petsc_pair_options = getParam<MooseEnumItem, std::string>(
        "pm_radiation_petsc_options_iname", "pm_radiation_petsc_options_value");
    Moose::PetscSupport::addPetscFlagsToPetscOptions(
        pm_radiation_petsc_options, "", *this, _pm_radiation_petsc_options);
    Moose::PetscSupport::addPetscPairsToPetscOptions(pm_radiation_petsc_pair_options,
                                                     _problem.mesh().dimension(),
                                                     "",
                                                     *this,
                                                     _pm_radiation_petsc_options);

    _pm_radiation_linear_control.real_valued_data["rel_tol"] = getParam<Real>("pm_radiation_l_tol");
    _pm_radiation_linear_control.real_valued_data["abs_tol"] =
        getParam<Real>("pm_radiation_l_abs_tol");
    _pm_radiation_linear_control.int_valued_data["max_its"] =
        getParam<unsigned int>("pm_radiation_l_max_its");
  }
  else
    checkDependentParameterError("pm_radiation_systems",
                                 {"pm_radiation_petsc_options",
                                  "pm_radiation_petsc_options_iname",
                                  "pm_radiation_petsc_options_value",
                                  "pm_radiation_l_tol",
                                  "pm_radiation_l_abs_tol",
                                  "pm_radiation_l_max_its",
                                  "pm_radiation_equation_relaxation",
                                  "pm_radiation_absolute_tolerance"},
                                 false);

  // We check for input errors with regards to the passive scalar equations. At the same time, we
  // set up the corresponding system numbers
  if (_has_passive_scalar_systems)
  {
    if (_passive_scalar_system_names.size() != _passive_scalar_equation_relaxation.size())
      paramError("passive_scalar_equation_relaxation",
                 "The number of equation relaxation parameters does not match the number of "
                 "passive scalar equations!");
    if (_passive_scalar_system_names.size() != _passive_scalar_absolute_tolerance.size())
      paramError("passive_scalar_absolute_tolerance",
                 "The number of absolute tolerances does not match the number of "
                 "passive scalar equations!");
  }
  if (_has_passive_scalar_systems)
  {
    const auto & passive_scalar_petsc_options =
        getParam<MultiMooseEnum>("passive_scalar_petsc_options");
    const auto & passive_scalar_petsc_pair_options = getParam<MooseEnumItem, std::string>(
        "passive_scalar_petsc_options_iname", "passive_scalar_petsc_options_value");
    Moose::PetscSupport::addPetscFlagsToPetscOptions(
        passive_scalar_petsc_options, "", *this, _passive_scalar_petsc_options);
    Moose::PetscSupport::addPetscPairsToPetscOptions(passive_scalar_petsc_pair_options,
                                                     _problem.mesh().dimension(),
                                                     "",
                                                     *this,
                                                     _passive_scalar_petsc_options);

    _passive_scalar_linear_control.real_valued_data["rel_tol"] =
        getParam<Real>("passive_scalar_l_tol");
    _passive_scalar_linear_control.real_valued_data["abs_tol"] =
        getParam<Real>("passive_scalar_l_abs_tol");
    _passive_scalar_linear_control.int_valued_data["max_its"] =
        getParam<unsigned int>("passive_scalar_l_max_its");
  }
  else
    checkDependentParameterError("passive_scalar_systems",
                                 {"passive_scalar_petsc_options",
                                  "passive_scalar_petsc_options_iname",
                                  "passive_scalar_petsc_options_value",
                                  "passive_scalar_l_tol",
                                  "passive_scalar_l_abs_tol",
                                  "passive_scalar_l_max_its",
                                  "passive_scalar_equation_relaxation",
                                  "passive_scalar_absolute_tolerance"},
                                 false);

  // We check for input errors with regards to the surrogate turbulence equations. At the same time,
  // we set up the corresponding system numbers
  if (_has_turbulence_systems)
  {
    if (_turbulence_system_names.size() != _turbulence_equation_relaxation.size())
      paramError("turbulence_equation_relaxation",
                 "The number of equation relaxation parameters does not match the number of "
                 "turbulence equations!");
    if (_turbulence_system_names.size() != _turbulence_absolute_tolerance.size())
      paramError("turbulence_absolute_tolerance",
                 "The number of absolute tolerances does not match the number of "
                 "turbulence equations!");
    if (_turbulence_field_min_limit.empty())
      // If no minimum bounds are given, initialize to default value 1e-8
      _turbulence_field_min_limit.resize(_turbulence_system_names.size(), 1e-8);

    // Assign turbulence field relaxation as 1.0 if not defined
    if (_turbulence_field_relaxation.empty())
      _turbulence_field_relaxation.resize(_turbulence_system_names.size(), 1.0);

    const auto & turbulence_petsc_options = getParam<MultiMooseEnum>("turbulence_petsc_options");
    const auto & turbulence_petsc_pair_options = getParam<MooseEnumItem, std::string>(
        "turbulence_petsc_options_iname", "turbulence_petsc_options_value");
    Moose::PetscSupport::addPetscFlagsToPetscOptions(
        turbulence_petsc_options, "", *this, _turbulence_petsc_options);
    Moose::PetscSupport::addPetscPairsToPetscOptions(turbulence_petsc_pair_options,
                                                     _problem.mesh().dimension(),
                                                     "",
                                                     *this,
                                                     _turbulence_petsc_options);

    _turbulence_linear_control.real_valued_data["rel_tol"] = getParam<Real>("turbulence_l_tol");
    _turbulence_linear_control.real_valued_data["abs_tol"] = getParam<Real>("turbulence_l_abs_tol");
    _turbulence_linear_control.int_valued_data["max_its"] =
        getParam<unsigned int>("turbulence_l_max_its");
  }
  else
    checkDependentParameterError("turbulence_systems",
                                 {"turbulence_petsc_options",
                                  "turbulence_petsc_options_iname",
                                  "turbulence_petsc_options_value",
                                  "turbulence_l_tol",
                                  "turbulence_l_abs_tol",
                                  "turbulence_l_max_its",
                                  "turbulence_equation_relaxation",
                                  "turbulence_field_relaxation",
                                  "turbulence_field_min_limit",
                                  "turbulence_absolute_tolerance"},
                                 false);

  if (_active_scalar_subcycles > 1 && !_solve_active_scalars_before_flow)
    paramError("active_scalar_subcycles",
               "Subcycling the active scalar equations requires them to be solved ahead of the "
               "flow, so that the flux transporting them is held fixed across the subcycles. Set "
               "'solve_active_scalars_before_flow' to true. Subcycling them in their default "
               "position, after the flow has been corrected, would advance them against a flux "
               "that changes between subcycles.");

  if (!_should_solve_momentum && _should_solve_pressure)
    paramError("should_solve_momentum",
               "Pressure correction requires solving the momentum equations.");
  if (_should_solve_momentum && !_should_solve_pressure)
    paramError("should_solve_pressure",
               "Solving momentum without a pressure corrector is not supported.");
  if (_has_solid_energy_system && !_should_solve_energy && _should_solve_solid_energy)
    paramError("should_solve_solid_energy",
               "Solid energy solve cannot be enabled when the fluid energy solve is disabled.");

  // We fetch the systems and their numbers for the momentum equations only if we solve them
  if (_should_solve_momentum)
    for (auto system_i : index_range(_momentum_system_names))
    {
      _momentum_system_numbers.push_back(_problem.linearSysNum(_momentum_system_names[system_i]));
      _momentum_systems.push_back(&_problem.getLinearSystem(_momentum_system_numbers[system_i]));
      _systems_to_solve.push_back(_momentum_systems.back());
    }

  if (_should_solve_pressure)
    _systems_to_solve.push_back(&_pressure_system);

  if (_has_energy_system && _should_solve_energy)
    _systems_to_solve.push_back(_energy_system);

  if (_has_solid_energy_system && _should_solve_solid_energy)
    _systems_to_solve.push_back(_solid_energy_system);

  // and for the turbulence surrogate equations
  if (_has_turbulence_systems && _should_solve_turbulence)
    for (auto system_i : index_range(_turbulence_system_names))
    {
      _turbulence_system_numbers.push_back(
          _problem.linearSysNum(_turbulence_system_names[system_i]));
      _turbulence_systems.push_back(
          &_problem.getLinearSystem(_turbulence_system_numbers[system_i]));
    }

  // and for the passive scalar equations
  if (_has_passive_scalar_systems && _should_solve_passive_scalars)
    for (auto system_i : index_range(_passive_scalar_system_names))
    {
      _passive_scalar_system_numbers.push_back(
          _problem.linearSysNum(_passive_scalar_system_names[system_i]));
      _passive_scalar_systems.push_back(
          &_problem.getLinearSystem(_passive_scalar_system_numbers[system_i]));
      if (_should_solve_passive_scalars)
        _systems_to_solve.push_back(_passive_scalar_systems.back());
    }

  // and for the participating media radiation equations
  if (_has_pm_radiation_systems && _should_solve_pm_radiation)
    for (auto system_i : index_range(_pm_radiation_system_names))
    {
      _pm_radiation_system_numbers.push_back(
          _problem.linearSysNum(_pm_radiation_system_names[system_i]));
      _pm_radiation_systems.push_back(
          &_problem.getLinearSystem(_pm_radiation_system_numbers[system_i]));
      _systems_to_solve.push_back(_pm_radiation_systems.back());
    }

  // and for the active scalar equations
  if (_has_active_scalar_systems && _should_solve_active_scalars)
    for (auto system_i : index_range(_active_scalar_system_names))
    {
      _active_scalar_system_numbers.push_back(
          _problem.linearSysNum(_active_scalar_system_names[system_i]));
      _active_scalar_systems.push_back(
          &_problem.getLinearSystem(_active_scalar_system_numbers[system_i]));
      _systems_to_solve.push_back(_active_scalar_systems.back());

      const auto & active_scalar_petsc_options =
          getParam<MultiMooseEnum>("active_scalar_petsc_options");
      const auto & active_scalar_petsc_pair_options = getParam<MooseEnumItem, std::string>(
          "active_scalar_petsc_options_iname", "active_scalar_petsc_options_value");
      Moose::PetscSupport::addPetscFlagsToPetscOptions(
          active_scalar_petsc_options, "", *this, _active_scalar_petsc_options);
      Moose::PetscSupport::addPetscPairsToPetscOptions(active_scalar_petsc_pair_options,
                                                       _problem.mesh().dimension(),
                                                       "",
                                                       *this,
                                                       _active_scalar_petsc_options);

      _active_scalar_linear_control.real_valued_data["rel_tol"] =
          getParam<Real>("active_scalar_l_tol");
      _active_scalar_linear_control.real_valued_data["abs_tol"] =
          getParam<Real>("active_scalar_l_abs_tol");
      _active_scalar_linear_control.int_valued_data["max_its"] =
          getParam<unsigned int>("active_scalar_l_max_its");
    }

  if (_active_scalar_equation_relaxation.size() != _active_scalar_system_names.size())
    paramError("active_scalar_equation_relaxation",
               "Should be the same size as the number of systems");

  // We disable the prefix here for the time being, the segregated solvers use a different approach
  // for setting the petsc parameters
  for (auto & system : _systems_to_solve)
    system->system().prefix_with_name(false);

  // Link CHT objects, this will also do some error checking
  // Make a copy for compatibility. These could change in the future
  // Convert _pm_radiation_systems to std::vector<SystemBase *>
  if (_cht.enabled())
  {
    if (!_should_solve_energy)
      paramError("should_solve_energy",
                 "Conjugate heat transfer requires solving the fluid energy equation.");
    if (_has_solid_energy_system && !_should_solve_solid_energy)
      paramError("should_solve_solid_energy",
                 "Conjugate heat transfer requires solving the solid energy equation.");

    std::vector<SystemBase *> pm_radiation_systems_base(_pm_radiation_systems.begin(),
                                                        _pm_radiation_systems.end());

    _cht.linkEnergySystems(_solid_energy_system, _energy_system, pm_radiation_systems_base);
  }
}

void
LinearAssemblySegregatedSolve::linkRhieChowUserObject()
{
  if (!_should_solve_momentum)
    return;

  _rc_uo =
      const_cast<RhieChowMassFlux *>(&getUserObject<RhieChowMassFlux>("rhie_chow_user_object"));
  _rc_uo->linkMomentumPressureSystems(
      _momentum_systems, _pressure_system, _momentum_system_numbers);

  // Initialize the face velocities in the RC object. On recover and checkpoint restart, the face
  // mass flux is restored from the checkpoint and must not be overwritten by a reconstruction from
  // the cell velocities, which is not the Rhie-Chow flux the previous run would have continued
  // with.
  if (!_app.isRecovering() && !_app.isRestarting())
    _rc_uo->initFaceMassFlux();
  _rc_uo->initCouplingField();
}

std::vector<std::pair<unsigned int, Real>>
LinearAssemblySegregatedSolve::solveMomentumPredictor()
{
  // Temporary storage for the (flux-normalized) residuals from
  // different momentum components
  std::vector<std::pair<unsigned int, Real>> its_normalized_residuals;

  LinearImplicitSystem & momentum_system_0 =
      cast_ref<LinearImplicitSystem &>(_momentum_systems[0]->system());

  libMesh::PetscLinearSolver<Real> & momentum_solver =
      cast_ref<libMesh::PetscLinearSolver<Real> &>(*momentum_system_0.get_linear_solver());

  // Solve the momentum equations.
  // TO DO: These equations are VERY similar. If we can store the differences (things coming from
  // BCs for example) separately, it is enough to construct one matrix.
  for (const auto system_i : index_range(_momentum_systems))
  {
    _problem.setCurrentLinearSystem(_momentum_system_numbers[system_i]);

    // We will need the right hand side and the solution of the next component
    LinearImplicitSystem & momentum_system =
        cast_ref<LinearImplicitSystem &>(_momentum_systems[system_i]->system());

    NumericVector<Number> & solution = *(momentum_system.solution);
    NumericVector<Number> & rhs = *(momentum_system.rhs);
    SparseMatrix<Number> & mmat = *(momentum_system.matrix);

    auto diff_diagonal = solution.zero_clone();

    // We assemble the matrix and the right hand side
    _problem.computeLinearSystemSys(momentum_system, mmat, rhs, /*compute_grads*/ true);

    // Still need to relax the right hand side with the same vector
    NS::FV::relaxMatrix(mmat, _momentum_equation_relaxation, *diff_diagonal);
    NS::FV::relaxRightHandSide(rhs, solution, *diff_diagonal);

    // The normalization factor depends on the right hand side so we need to recompute it for this
    // component
    Real norm_factor = NS::FV::computeNormalizationFactor(solution, mmat, rhs);

    // Very important, for deciding the convergence, we need the unpreconditioned
    // norms in the linear solve
    LibmeshPetscCall(KSPSetNormType(momentum_solver.ksp(), KSP_NORM_UNPRECONDITIONED));
    // Solve this component. We don't update the ghosted solution yet, that will come at the end
    // of the corrector step. Also setting the linear tolerances and maximum iteration counts.
    _momentum_linear_control.real_valued_data["abs_tol"] = _momentum_l_abs_tol * norm_factor;
    momentum_solver.set_solver_configuration(_momentum_linear_control);

    // We solve the equation
    auto its_resid_pair = momentum_solver.solve(mmat, mmat, solution, rhs);
    momentum_system.update();

    // We will reuse the preconditioner for every momentum system
    if (system_i == 0)
      momentum_solver.reuse_preconditioner(true);

    // Save the normalized residual
    its_normalized_residuals.push_back(
        std::make_pair(its_resid_pair.first, momentum_solver.get_initial_residual() / norm_factor));

    if (_print_fields)
    {
      _console << " matrix when we solve " << std::endl;
      mmat.print();
      _console << " rhs when we solve " << std::endl;
      rhs.print();
      _console << " velocity solution component " << system_i << std::endl;
      solution.print();
      _console << "Norm factor " << norm_factor << std::endl;
      _console << Moose::stringify(momentum_solver.get_initial_residual()) << std::endl;
    }

    // Printing residuals
    _console << " Momentum equation:"
             << (_momentum_systems.size() > 1
                     ? std::string(" Component ") + std::to_string(system_i + 1) + std::string(" ")
                     : std::string(" "))
             << COLOR_GREEN << its_normalized_residuals[system_i].second << COLOR_DEFAULT
             << " Linear its: " << its_normalized_residuals[system_i].first << std::endl;
  }

  // Each component's assembly computed its gradient before that component was solved. Solving the
  // momentum systems does not refresh those fields, so they still contain the pre-solve velocity
  // gradients required by the reconstructed pressure-gradient update.
  if (_should_solve_pressure)
    _rc_uo->finalizeMomentumPredictor();

  for (const auto system_i : index_range(_momentum_systems))
  {
    LinearImplicitSystem & momentum_system =
        cast_ref<LinearImplicitSystem &>(_momentum_systems[system_i]->system());
    _momentum_systems[system_i]->setSolution(*(momentum_system.current_local_solution));
    _momentum_systems[system_i]->copyPreviousSolutions(Moose::SolutionIterationType::Nonlinear);
  }

  // We reset this to ensure the preconditioner is computed again when we go to the momentum
  // predictor, if the number of reuses has been met
  momentum_solver.reuse_preconditioner(
      (_momentum_pc_solve_counter % _momentum_pc_recompute_frequency) != 0);
  ++_momentum_pc_solve_counter;

  return its_normalized_residuals;
}

void
LinearAssemblySegregatedSolve::initialSetup()
{
  if (_cht.enabled())
  {
    _cht.deduceCHTBoundaryCoupling();
    _cht.setupConjugateHeatTransferContainers();
  }
}

std::pair<unsigned int, Real>
LinearAssemblySegregatedSolve::solvePressureCorrector()
{
  _problem.setCurrentLinearSystem(_pressure_sys_number);

  // We will need some members from the linear system
  LinearImplicitSystem & pressure_system =
      cast_ref<LinearImplicitSystem &>(_pressure_system.system());

  // We will need the solution, the right hand side and the matrix
  NumericVector<Number> & current_local_solution = *(pressure_system.current_local_solution);
  NumericVector<Number> & solution = *(pressure_system.solution);
  SparseMatrix<Number> & mmat = *(pressure_system.matrix);
  NumericVector<Number> & rhs = *(pressure_system.rhs);

  // Fetch the linear solver from the system
  libMesh::PetscLinearSolver<Real> & pressure_solver =
      cast_ref<libMesh::PetscLinearSolver<Real> &>(*pressure_system.get_linear_solver());

  _problem.computeLinearSystemSys(pressure_system, mmat, rhs, false);

  if (_print_fields)
  {
    _console << "Pressure matrix" << std::endl;
    mmat.print();
  }

  // We compute the normalization factors based on the fluxes
  Real norm_factor = NS::FV::computeNormalizationFactor(solution, mmat, rhs);

  // We need the non-preconditioned norm to be consistent with the norm factor
  LibmeshPetscCall(KSPSetNormType(pressure_solver.ksp(), KSP_NORM_UNPRECONDITIONED));

  // Setting the linear tolerances and maximum iteration counts
  _pressure_linear_control.real_valued_data["abs_tol"] = _pressure_l_abs_tol * norm_factor;
  pressure_solver.set_solver_configuration(_pressure_linear_control);

  if (_pin_pressure)
    NS::FV::constrainSystem(mmat, rhs, _pressure_pin_value, _pressure_pin_dof);
  pressure_system.update();

  // Optionally reuse the pressure preconditioner across SIMPLE iterations to amortize its setup
  // cost. We rebuild it on the first solve and then once every _pressure_pc_recompute_frequency
  // solves, reusing it in between. With the default frequency of 1 this rebuilds on every solve.
  pressure_solver.reuse_preconditioner(
      (_pressure_pc_solve_counter++ % _pressure_pc_recompute_frequency) != 0);

  auto its_res_pair = pressure_solver.solve(mmat, mmat, solution, rhs);
  pressure_system.update();

  if (_print_fields)
  {
    _console << " rhs when we solve pressure " << std::endl;
    rhs.print();
    _console << " Pressure " << std::endl;
    solution.print();
    _console << "Norm factor " << norm_factor << std::endl;
  }

  _pressure_system.setSolution(current_local_solution);

  const auto residuals =
      std::make_pair(its_res_pair.first, pressure_solver.get_initial_residual() / norm_factor);

  _console << " Pressure equation: " << COLOR_GREEN << residuals.second << COLOR_DEFAULT
           << " Linear its: " << residuals.first << std::endl;

  return residuals;
}

std::pair<unsigned int, Real>
LinearAssemblySegregatedSolve::solveSolidEnergy()
{
  _problem.setCurrentLinearSystem(_solid_energy_sys_number);

  // We will need some members from the linear system
  LinearImplicitSystem & system = cast_ref<LinearImplicitSystem &>(_solid_energy_system->system());

  // We will need the solution, the right hand side and the matrix
  NumericVector<Number> & current_local_solution = *(system.current_local_solution);
  NumericVector<Number> & solution = *(system.solution);
  SparseMatrix<Number> & mmat = *(system.matrix);
  NumericVector<Number> & rhs = *(system.rhs);

  // Fetch the linear solver from the system
  libMesh::PetscLinearSolver<Real> & solver =
      cast_ref<libMesh::PetscLinearSolver<Real> &>(*system.get_linear_solver());

  _problem.computeLinearSystemSys(system, mmat, rhs, false);

  if (_print_fields)
  {
    _console << "Solid energy matrix" << std::endl;
    mmat.print();
  }

  // We compute the normalization factors based on the fluxes
  Real norm_factor = NS::FV::computeNormalizationFactor(solution, mmat, rhs);

  // We need the non-preconditioned norm to be consistent with the norm factor
  LibmeshPetscCall(KSPSetNormType(solver.ksp(), KSP_NORM_UNPRECONDITIONED));

  // Setting the linear tolerances and maximum iteration counts
  _solid_energy_linear_control.real_valued_data["abs_tol"] = _solid_energy_l_abs_tol * norm_factor;
  solver.set_solver_configuration(_solid_energy_linear_control);

  // Handle preconditioner reuse logic
  solver.reuse_preconditioner(
      (_solid_energy_pc_solve_counter % _solid_energy_pc_recompute_frequency) != 0);
  ++_solid_energy_pc_solve_counter;

  auto its_res_pair = solver.solve(mmat, mmat, solution, rhs);
  system.update();

  if (_print_fields)
  {
    _console << " rhs when we solve solid energy " << std::endl;
    rhs.print();
    _console << " Solid energy " << std::endl;
    solution.print();
    _console << "Norm factor " << norm_factor << std::endl;
  }

  _solid_energy_system->setSolution(current_local_solution);

  _solid_energy_system->copyPreviousSolutions(Moose::SolutionIterationType::Nonlinear);

  const auto residuals =
      std::make_pair(its_res_pair.first, solver.get_initial_residual() / norm_factor);

  _console << " Solid energy equation: " << COLOR_GREEN << residuals.second << COLOR_DEFAULT
           << " Linear its: " << residuals.first << std::endl;

  return residuals;
}

std::pair<unsigned int, Real>
LinearAssemblySegregatedSolve::correctVelocity(const bool recompute_face_mass_flux,
                                               const SolverParams & solver_params)
{
  // Compute the coupling fields between the momentum and pressure equations using the pressure
  // gradient captured before the current momentum predictor was assembled.
  _rc_uo->computeHbyA(_print_fields);

  // We set the preconditioner/controllable parameters for the pressure equations through
  // petsc options. Linear tolerances will be overridden within the solver.
  Moose::PetscSupport::petscSetOptions(_pressure_petsc_options, solver_params);

  // Solve the pressure corrector
  const auto residuals = solvePressureCorrector();

  // Update face fluxes using the pressure-correction solution (before pressure relaxation). In
  // certain segregated solver algorithms (like PISO) this is only done on the last iteration.
  if (recompute_face_mass_flux)
    _rc_uo->computeFaceMassFlux();

  // Reconstructed gradients use the unrelaxed pressure and its conservative face flux to form
  // the candidate pressure gradient that corrects cell velocity exactly. Relaxed feedback is
  // published below after the relaxed pressure solution has been computed. Here,
  // mdot = [(rhoHbyA)_f - (rho/A)_f grad(p)_face] dot normal * S. Only the unrelaxed pressure
  // makes div(mdot) = 0; using a relaxed pressure would leave a continuity residual.
  _rc_uo->preparePressureRelaxation();

  auto & pressure_current_solution = *(_pressure_system.system().current_local_solution.get());
  auto & pressure_old_solution = *(_pressure_system.solutionPreviousNewton());

  // Relax the pressure update for the next momentum predictor. The parallel solution is relaxed
  // and then localized because libMesh rebuilds current_local_solution from it for output and
  // when advancing the time history.
  NS::FV::relaxSolutionUpdate(
      *_pressure_system.system().solution, pressure_old_solution, _pressure_variable_relaxation);
  _pressure_system.system().update();

  // Overwrite old solution
  pressure_old_solution = pressure_current_solution;
  _pressure_system.setSolution(pressure_current_solution);

  // Refresh other registered pressure gradients from the relaxed pressure, then publish relaxed
  // reconstructed coupling feedback for the next momentum predictor. Without reconstruction,
  // preserve the existing update of cell velocity from the relaxed pressure gradient.
  _rc_uo->finalizePressureCorrector();

  return residuals;
}

std::pair<unsigned int, Real>
LinearAssemblySegregatedSolve::solveAdvectedSystem(const unsigned int system_num,
                                                   LinearSystem & system,
                                                   const Real relaxation_factor,
                                                   libMesh::SolverConfiguration & solver_config,
                                                   const Real absolute_tol,
                                                   const bool reuse_pc,
                                                   const Real field_relaxation,
                                                   const Real min_value_limiter)
{
  _problem.setCurrentLinearSystem(system_num);

  // We will need some members from the implicit linear system
  LinearImplicitSystem & li_system = cast_ref<LinearImplicitSystem &>(system.system());

  // We will need the solution, the right hand side and the matrix
  NumericVector<Number> & current_local_solution = *(li_system.current_local_solution);
  NumericVector<Number> & solution = *(li_system.solution);
  SparseMatrix<Number> & mmat = *(li_system.matrix);
  NumericVector<Number> & rhs = *(li_system.rhs);

  // We need a vector that stores the (diagonal_relaxed-original_diagonal) vector
  auto diff_diagonal = solution.zero_clone();

  // Fetch the linear solver from the system
  libMesh::PetscLinearSolver<Real> & linear_solver =
      cast_ref<libMesh::PetscLinearSolver<Real> &>(*li_system.get_linear_solver());

  _problem.computeLinearSystemSys(li_system, mmat, rhs, true);

  // Go and relax the system matrix and the right hand side
  NS::FV::relaxMatrix(mmat, relaxation_factor, *diff_diagonal);
  NS::FV::relaxRightHandSide(rhs, solution, *diff_diagonal);

  if (_print_fields)
  {
    _console << system.name() << " system matrix" << std::endl;
    mmat.print();
  }

  // We compute the normalization factors based on the fluxes
  Real norm_factor = NS::FV::computeNormalizationFactor(solution, mmat, rhs);

  // We need the non-preconditioned norm to be consistent with the norm factor
  LibmeshPetscCall(KSPSetNormType(linear_solver.ksp(), KSP_NORM_UNPRECONDITIONED));

  // Setting the linear tolerances and maximum iteration counts
  solver_config.real_valued_data["abs_tol"] = absolute_tol * norm_factor;
  linear_solver.set_solver_configuration(solver_config);

  // Preconditioner reuse to reduce computational cost
  linear_solver.reuse_preconditioner(reuse_pc);

  // Solve the system
  auto its_res_pair = linear_solver.solve(mmat, mmat, solution, rhs);

  if (_print_fields)
  {
    _console << " rhs when we solve " << system.name() << std::endl;
    rhs.print();
    _console << system.name() << " solution " << std::endl;
    solution.print();
    _console << " Norm factor " << norm_factor << std::endl;
  }

  // Limit and relax the parallel solution, then localize it. libMesh rebuilds
  // current_local_solution from solution for output and when advancing the time history, so a
  // limit or relaxation applied only to current_local_solution would be lost there.

  // Limiting scalar solution
  if (min_value_limiter != std::numeric_limits<Real>::min())
    NS::FV::limitSolutionUpdate(solution, min_value_limiter);

  // Relax the field update for the next momentum predictor
  if (field_relaxation != 1.0)
  {
    auto & old_local_solution = *(system.solutionPreviousNewton());
    NS::FV::relaxSolutionUpdate(solution, old_local_solution, field_relaxation);
  }

  li_system.update();
  system.setSolution(current_local_solution);

  // Store the accepted, possibly field-relaxed solution.
  // This must also occur when field_relaxation == 1.
  system.copyPreviousSolutions(Moose::SolutionIterationType::Nonlinear);

  const auto residuals =
      std::make_pair(its_res_pair.first, linear_solver.get_initial_residual() / norm_factor);

  _console << " Advected system: " << system.name() << " " << COLOR_GREEN << residuals.second
           << COLOR_DEFAULT << " Linear its: " << residuals.first << std::endl;

  return residuals;
}

void
LinearAssemblySegregatedSolve::advanceSubcycleOldState(LinearSystem & system) const
{
  system.solutionOld() = *(system.system().current_local_solution);
  system.solutionOld().close();

  if (auto * const previous_solution = system.solutionPreviousNewton())
  {
    *previous_solution = system.solutionOld();
    previous_solution->close();
  }
}

std::vector<std::pair<unsigned int, Real>>
LinearAssemblySegregatedSolve::solveActiveScalarSystems(const SolverParams & solver_params)
{
  std::vector<std::pair<unsigned int, Real>> residuals(_active_scalar_system_names.size(),
                                                       std::make_pair(0, 0.0));

  // Subcycling only means something when there is a time derivative to subdivide
  const unsigned int subcycles = _problem.isTransient() ? _active_scalar_subcycles : 1;

  const Real global_dt = _problem.dt();
  const Real global_time = _problem.time();
  const Real global_time_old = _problem.timeOld();
  const Real subcycle_dt = global_dt / subcycles;

  for (const auto subcycle : make_range(subcycles))
  {
    if (subcycles > 1)
    {
      // Present each subcycle to the time integrator as a step of its own, so that the time
      // derivative kernels see the reduced step rather than the whole one
      _problem.dt() = subcycle_dt;
      _problem.timeOld() = global_time_old + subcycle * subcycle_dt;
      _problem.time() = _problem.timeOld() + subcycle_dt;

      if (subcycle > 0)
        for (auto * const system : _active_scalar_systems)
          advanceSubcycleOldState(*system);
    }

    _problem.execute(EXEC_NONLINEAR);

    // We set the preconditioner/controllable parameters through petsc options. Linear
    // tolerances will be overridden within the solver.
    Moose::PetscSupport::petscSetOptions(_active_scalar_petsc_options, solver_params);
    for (const auto i : index_range(_active_scalar_system_names))
    {
      // The preconditioner reuse counter is advanced here as it is in the unsubcycled path, so
      // that a subcycled solve recomputes the preconditioner on the same schedule.
      const auto residual = solveAdvectedSystem(
          _active_scalar_system_numbers[i],
          *_active_scalar_systems[i],
          _active_scalar_equation_relaxation[i],
          _active_scalar_linear_control,
          _active_scalar_l_abs_tol,
          (_active_scalar_pc_solve_counter % _active_scalar_pc_recompute_frequency) != 0);
      // Report the residual of the last subcycle, which is the one that leaves the state the
      // outer iteration will see
      residuals[i] = residual;
    }
    ++_active_scalar_pc_solve_counter;
  }

  if (subcycles > 1)
  {
    _problem.dt() = global_dt;
    _problem.timeOld() = global_time_old;
    _problem.time() = global_time;
  }

  return residuals;
}

bool
LinearAssemblySegregatedSolve::solve()
{
  // Do not solve if problem is set not to
  if (!_problem.shouldSolve())
    return true;

  Moose::PetscSupport::PetscOptionsScope petsc_options_scope(_problem);

  // Dummy solver parameter file which is needed for switching petsc options
  SolverParams solver_params;
  solver_params._type = Moose::SolveType::ST_LINEAR;
  solver_params._line_search = Moose::LineSearchType::LS_NONE;

  // Initialize the SIMPLE iteration counter
  unsigned int simple_iteration_counter = 0;

  // Reset all the PC solve counters for preconditioner re-use
  _momentum_pc_solve_counter = 0;
  _pressure_pc_solve_counter = 0;
  _energy_pc_solve_counter = 0;
  _solid_energy_pc_solve_counter = 0;
  _passive_scalar_pc_solve_counter = 0;
  _turbulence_pc_solve_counter = 0;
  _active_scalar_pc_solve_counter = 0;

  // We set up the residual storage and the corresponding tolerances.
  ResidualStorage residual_storage = setupResidualStorage();
  auto & ns_residuals = residual_storage.ns_residuals;
  auto & ns_abs_tols = residual_storage.ns_abs_tols;
  const auto & momentum_indices = residual_storage.momentum_indices;
  const auto pressure_index = residual_storage.pressure_index;
  const auto energy_index = residual_storage.energy_index;
  const auto solid_energy_index = residual_storage.solid_energy_index;
  const auto & active_scalar_indices = residual_storage.active_scalar_indices;
  const auto & turbulence_indices = residual_storage.turbulence_indices;
  const auto & pm_radiation_indices = residual_storage.pm_radiation_indices;

  bool converged = residual_storage.converged;

  // Loop until converged or hit the maximum allowed iteration number
  if (_cht.enabled() && _should_solve_energy)
    _cht.initializeCHTCouplingFields();

  while (simple_iteration_counter < _num_iterations && !converged)
  {
    simple_iteration_counter++;

    // We set the preconditioner/controllable parameters through petsc options. Linear
    // tolerances will be overridden within the solver. In case of a segregated momentum
    // solver, we assume that every velocity component uses the same preconditioner
    if (_should_solve_momentum)
      Moose::PetscSupport::petscSetOptions(_momentum_petsc_options, solver_params);

    // Initialize base and coupling pressure gradients. After this we reuse the last gradients
    // until the pressure corrector finalizes a new coupling field.
    if (_should_solve_pressure && simple_iteration_counter == 1)
      _rc_uo->initPressureGradient();

    // Capture the lagged velocity and coupling pressure gradients before momentum assembly.
    if (_should_solve_momentum && _should_solve_pressure)
      _rc_uo->prepareMomentumPredictor();

    _console << "Iteration " << simple_iteration_counter << " Initial residual norms:" << std::endl;

    // The active scalars may be solved ahead of the flow. Doing so lets them be subcycled against
    // the flux left by the previous outer iteration, which is held fixed across the subcycles, and
    // it is the arrangement an explicit bounded correction on those equations requires.
    if (_has_active_scalar_systems && _should_solve_active_scalars &&
        _solve_active_scalars_before_flow)
    {
      const auto active_scalar_residuals = solveActiveScalarSystems(solver_params);
      for (const auto i : index_range(_active_scalar_system_names))
        ns_residuals[active_scalar_indices[i]] = active_scalar_residuals[i];
    }

    // Solve the momentum predictor step
    if (_should_solve_momentum)
    {
      auto momentum_residual = solveMomentumPredictor();
      for (const auto system_i : index_range(momentum_residual))
        ns_residuals[momentum_indices[system_i]] = momentum_residual[system_i];
    }

    // Now we correct the velocity, this function depends on the method, it differs for
    // SIMPLE/PIMPLE, this returns the pressure errors
    if (_should_solve_pressure)
      ns_residuals[pressure_index] = correctVelocity(true, solver_params);

    // If we have an energy equation, solve it here.We assume the material properties in the
    // Navier-Stokes equations depend on temperature, therefore we can not solve for temperature
    // outside of the velocity-pressure loop
    if (_has_energy_system && _should_solve_energy)
    {
      // If there is no CHT specified this will just do go once through this block
      _cht.resetCHTConvergence();
      while (!_cht.converged())
      {
        if (_cht.enabled())
          _cht.updateCHTBoundaryCouplingFields(NS::CHTSide::FLUID);

        // We set the preconditioner/controllable parameters through petsc options. Linear
        // tolerances will be overridden within the solver.
        Moose::PetscSupport::petscSetOptions(_energy_petsc_options, solver_params);
        ns_residuals[energy_index] =
            solveAdvectedSystem(_energy_sys_number,
                                *_energy_system,
                                _energy_equation_relaxation,
                                _energy_linear_control,
                                _energy_l_abs_tol,
                                (_energy_pc_solve_counter++ % _energy_pc_recompute_frequency) != 0,
                                _energy_field_relaxation);

        if (_has_pm_radiation_systems && _should_solve_pm_radiation)
        {
          // We set the preconditioner/controllable parameters through petsc options. Linear
          // tolerances will be overridden within the solver.
          Moose::PetscSupport::petscSetOptions(_pm_radiation_petsc_options, solver_params);
          for (const auto i : index_range(_pm_radiation_system_names))
          {
            ns_residuals[pm_radiation_indices[i]] =
                solveAdvectedSystem(_pm_radiation_system_numbers[i],
                                    *_pm_radiation_systems[i],
                                    _pm_radiation_equation_relaxation[i],
                                    _pm_radiation_linear_control,
                                    _pm_radiation_l_abs_tol,
                                    /*reuse_pc*/ false);
          }
        }

        if (_has_solid_energy_system && _should_solve_solid_energy)
        {
          // For now we only update gradients if cht is needed, might change in the future
          if (_cht.enabled())
          {
            _energy_system->computeGradients();
            _cht.updateCHTBoundaryCouplingFields(NS::CHTSide::SOLID);
          }

          // We set the preconditioner/controllable parameters through petsc options. Linear
          // tolerances will be overridden within the solver.
          Moose::PetscSupport::petscSetOptions(_solid_energy_petsc_options, solver_params);
          ns_residuals[solid_energy_index] = solveSolidEnergy();

          // For now we only update gradients if cht is needed, might change in the future
          if (_cht.enabled())
            _solid_energy_system->computeGradients();
        }

        if (_cht.enabled())
        {
          _cht.sumIntegratedFluxes();
          _cht.printIntegratedFluxes();
        }

        _cht.incrementCHTIterators();
      }
      if (_cht.enabled())
        _cht.resetIntegratedFluxes();
    }

    // If we have active scalar equations, solve them here in case they depend on temperature
    // or they affect the fluid properties such that they must be solved concurrently with
    // pressure and velocity
    if (_has_active_scalar_systems && _should_solve_active_scalars &&
        !_solve_active_scalars_before_flow)
    {
      _problem.execute(EXEC_NONLINEAR);

      // We set the preconditioner/controllable parameters through petsc options. Linear
      // tolerances will be overridden within the solver.
      Moose::PetscSupport::petscSetOptions(_active_scalar_petsc_options, solver_params);
      for (const auto i : index_range(_active_scalar_system_names))
        ns_residuals[active_scalar_indices[i]] = solveAdvectedSystem(
            _active_scalar_system_numbers[i],
            *_active_scalar_systems[i],
            _active_scalar_equation_relaxation[i],
            _active_scalar_linear_control,
            _active_scalar_l_abs_tol,
            (_active_scalar_pc_solve_counter % _active_scalar_pc_recompute_frequency) != 0);
      ++_active_scalar_pc_solve_counter;
    }

    // If we have turbulence equations, solve them here.
    // The turbulent viscosity depends on the value of the turbulence surrogate variables
    if (_has_turbulence_systems && _should_solve_turbulence)
    {
      // We set the preconditioner/controllable parameters through petsc options. Linear
      // tolerances will be overridden within the solver.
      Moose::PetscSupport::petscSetOptions(_turbulence_petsc_options, solver_params);
      for (const auto i : index_range(_turbulence_system_names))
      {
        ns_residuals[turbulence_indices[i]] = solveAdvectedSystem(
            _turbulence_system_numbers[i],
            *_turbulence_systems[i],
            _turbulence_equation_relaxation[i],
            _turbulence_linear_control,
            _turbulence_l_abs_tol,
            (_turbulence_pc_solve_counter % _turbulence_pc_recompute_frequency) != 0,
            _turbulence_field_relaxation[i],
            _turbulence_field_min_limit[i]);
      }
      ++_turbulence_pc_solve_counter;
    }

    _problem.execute(EXEC_NONLINEAR);
    _problem.execute(EXEC_MULTISYSTEM_FIXED_POINT_ITERATION_END);

    converged = NS::FV::converged(ns_residuals, ns_abs_tols);
  }

  // If we have passive scalar equations, solve them here. We assume the material properties in
  // the Navier-Stokes equations do not depend on passive scalars, as they are passive, therefore
  // we solve outside of the velocity-pressure loop
  if (_has_passive_scalar_systems && _should_solve_passive_scalars &&
      (converged || _continue_on_max_its))
  {
    // The reason why we need more than one iteration is due to the matrix relaxation
    // which can be used to stabilize the equations
    bool passive_scalar_converged = false;
    unsigned int ps_iteration_counter = 0;

    _console << "Passive scalar iteration " << ps_iteration_counter
             << " Initial residual norms:" << std::endl;

    while (ps_iteration_counter < _num_iterations && !passive_scalar_converged)
    {
      ps_iteration_counter++;
      std::vector<std::pair<unsigned int, Real>> scalar_residuals(
          _passive_scalar_system_names.size(), std::make_pair(0, 1.0));
      std::vector<Real> scalar_abs_tols;
      for (const auto scalar_tol : _passive_scalar_absolute_tolerance)
        scalar_abs_tols.push_back(scalar_tol);

      // We set the preconditioner/controllable parameters through petsc options. Linear
      // tolerances will be overridden within the solver.
      Moose::PetscSupport::petscSetOptions(_passive_scalar_petsc_options, solver_params);
      for (const auto i : index_range(_passive_scalar_system_names))
        scalar_residuals[i] = solveAdvectedSystem(
            _passive_scalar_system_numbers[i],
            *_passive_scalar_systems[i],
            _passive_scalar_equation_relaxation[i],
            _passive_scalar_linear_control,
            _passive_scalar_l_abs_tol,
            (_passive_scalar_pc_solve_counter % _passive_scalar_pc_recompute_frequency) != 0);
      ++_passive_scalar_pc_solve_counter;

      passive_scalar_converged = NS::FV::converged(scalar_residuals, scalar_abs_tols);
    }

    // Both flow and scalars must converge
    converged = passive_scalar_converged && converged;
  }

  converged = _continue_on_max_its ? true : converged;

  return converged;
}

LinearAssemblySegregatedSolve::ResidualStorage
LinearAssemblySegregatedSolve::setupResidualStorage() const
{
  ResidualStorage storage;

  // Residual store: position in this vector defines the ordering used by NS::FV::converged()
  // Each entry holds (linear its, normalized residual) for one system
  if (_should_solve_momentum)
    for (const auto system_i : index_range(_momentum_systems))
    {
      storage.momentum_indices.push_back(storage.ns_residuals.size());
      storage.ns_residuals.push_back(std::make_pair(0, 1.0));

      const auto abs_tol = _momentum_absolute_tolerance.size() == 1
                               ? _momentum_absolute_tolerance[0]
                               : _momentum_absolute_tolerance[system_i];
      storage.ns_abs_tols.push_back(abs_tol);
    }

  if (_should_solve_pressure)
  {
    storage.pressure_index = storage.ns_residuals.size();
    storage.ns_residuals.push_back(std::make_pair(0, 1.0));
    storage.ns_abs_tols.push_back(_pressure_absolute_tolerance);
  }

  if (_has_energy_system && _should_solve_energy)
  {
    storage.energy_index = storage.ns_residuals.size();
    storage.ns_residuals.push_back(std::make_pair(0, 1.0));
    storage.ns_abs_tols.push_back(_energy_absolute_tolerance);
  }

  if (_has_solid_energy_system && _should_solve_solid_energy)
  {
    storage.solid_energy_index = storage.ns_residuals.size();
    storage.ns_residuals.push_back(std::make_pair(0, 1.0));
    storage.ns_abs_tols.push_back(_solid_energy_absolute_tolerance);
  }

  if (_has_active_scalar_systems && _should_solve_active_scalars)
    for (const auto i : index_range(_active_scalar_system_names))
    {
      storage.active_scalar_indices.push_back(storage.ns_residuals.size());
      storage.ns_residuals.push_back(std::make_pair(0, 1.0));
      storage.ns_abs_tols.push_back(_active_scalar_absolute_tolerance[i]);
    }

  if (_has_turbulence_systems && _should_solve_turbulence)
    for (const auto i : index_range(_turbulence_system_names))
    {
      storage.turbulence_indices.push_back(storage.ns_residuals.size());
      storage.ns_residuals.push_back(std::make_pair(0, 1.0));
      storage.ns_abs_tols.push_back(_turbulence_absolute_tolerance[i]);
    }

  if (_has_pm_radiation_systems && _should_solve_pm_radiation)
    for (const auto i : index_range(_pm_radiation_system_names))
    {
      storage.pm_radiation_indices.push_back(storage.ns_residuals.size());
      storage.ns_residuals.push_back(std::make_pair(0, 1.0));
      storage.ns_abs_tols.push_back(_pm_radiation_absolute_tolerance[i]);
    }

  storage.converged = storage.ns_residuals.empty();
  return storage;
}

void
LinearAssemblySegregatedSolve::setupPressurePin()
{
  if (_pin_pressure)
    _pressure_pin_dof = NS::FV::findPointDoFID(_problem.getVariable(0, "pressure"),
                                               _problem.mesh(),
                                               getParam<Point>("pressure_pin_point"));
}

void
LinearAssemblySegregatedSolve::checkDependentParameterError(
    const std::string & main_parameter,
    const std::vector<std::string> & dependent_parameters,
    const bool should_be_defined)
{
  for (const auto & param : dependent_parameters)
    if (parameters().isParamSetByUser(param) == !should_be_defined)
      paramError(param,
                 "This parameter should " + std::string(should_be_defined ? "" : "not") +
                     " be given by the user with the corresponding " + main_parameter +
                     " setting!");
}
