//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

// Moose includes
#include "RhieChowMassFlux.h"
#include "CHTHandler.h"
#include "SolveObject.h"
#include "UserObjectInterface.h"
#include "PetscSupport.h"
#include "SolverParams.h"
#include "SegregatedSolverUtils.h"

// Libmesh includes
#include "libmesh/solver_configuration.h"
#include "libmesh/petsc_vector.h"
#include "libmesh/petsc_matrix.h"
#include "libmesh/equation_systems.h"

/**
 * Solver configuration class used with the linear solvers in a SIMPLE solver.
 */
class SIMPLESolverConfiguration : public libMesh::SolverConfiguration
{
  /**
   * Override this to make sure the PETSc options are not overwritten in the linear solver
   */
  virtual void configure_solver() override {}
};

/**
 * Common base class for segregated solvers for the Navier-Stokes
 * equations with linear FV assembly routines.
 */
class LinearAssemblySegregatedSolve : public SolveObject, public UserObjectInterface
{
public:
  LinearAssemblySegregatedSolve(Executioner & ex);

  static InputParameters validParams();

  virtual void setInnerSolve(SolveObject &) override
  {
    mooseError("Cannot set inner solve object for solves that inherit from "
               "LinearAssemblySegregatedSolve");
  }

  /// Fetch the Rhie Chow user object that is reponsible for determining face
  /// velocities and mass flux
  void linkRhieChowUserObject();

  /// Setup pressure pin if there is need for one
  void setupPressurePin();

  /// Check if the user defined time kernels
  virtual void checkIntegrity() {}

  virtual void initialSetup() override;

  /**
   * Performs the momentum pressure coupling.
   * @return True if solver is converged.
   */
  virtual bool solve() override;

  /// Return pointers to the systems which are solved for within this object
  const std::vector<LinearSystem *> systemsToSolve() const { return _systems_to_solve; }

protected:
  void checkDependentParameterError(const std::string & main_parameter,
                                    const std::vector<std::string> & dependent_parameters,
                                    const bool should_be_defined);

  /// Solve a momentum predictor step with a fixed pressure field
  /// @return A vector of (number of linear iterations, normalized residual norm) pairs for
  /// the momentum equations. The length of the vector equals the dimensionality of
  /// the domain.
  std::vector<std::pair<unsigned int, Real>> solveMomentumPredictor();

  /// Solve a pressure corrector step.
  /// @return The number of linear iterations and the normalized residual norm of
  /// the pressure equation.
  std::pair<unsigned int, Real> solvePressureCorrector();

  /**
   * Assembles and relaxes the momentum predictor of one component, letting the Rhie-Chow object
   * see the operator before relaxation and add its explicit forcing after. With
   * \p prepare_without_solve the system vectors are closed first, for a predictor that is
   * assembled for its coefficients only and never solved.
   */
  void assembleMomentumPredictorOperator(const unsigned int system_i,
                                         const bool prepare_without_solve = false);

  /**
   * Lets a derived solve refresh whatever pressure-equation sources it owns once H/A has been
   * computed and before the pressure corrector is assembled. The reduced-pressure diffuse
   * interface solve publishes its surface-tension, hydrostatic and transient-projection face
   * fluxes here; they are part of the pressure equation, so they have to be rebuilt for every
   * corrector rather than only at startup.
   */
  virtual void postPreparePressureCorrectorState() {}

  /**
   * Lets a derived solve refresh state that depends on the published corrected velocity, which is
   * only valid once the corrector has written it.
   */
  virtual void postPublishPressureCorrectedState() {}

  /// Computes new velocity field based on computed pressure gradients
  /// @param recompute_face_mass_flux If we want to recompute the face flux too
  /// @param solver_params Dummy solver parameter object for the linear solve
  virtual std::pair<unsigned int, Real> correctVelocity(const bool recompute_face_mass_flux,
                                                        const SolverParams & solver_params);

  /// Solve an equation which contains an advection term that depends
  /// on the solution of the segregated Navier-Stokes equations.
  /// @param system_num The number of the system which is solved
  /// @param system Reference to the system which is solved
  /// @param relaxation_factor The relaxation factor for matrix relaxation
  /// @param solver_config The solver configuration object for the linear solve
  /// @param abs_tol The scaled absolute tolerance for the linear solve
  /// @param reuse_pc Whether to reuse the preconditioning from the previous solve
  /// @param field_relaxation (optional) The relaxation factor for fields if relax_fields is true. Default value is 1.0.
  /// @param min_value_limiter (optional) The minimum value for the solution field
  /// @return The normalized residual norm of the equation.
  std::pair<unsigned int, Real>
  solveAdvectedSystem(const unsigned int system_num,
                      LinearSystem & system,
                      const Real relaxation_factor,
                      libMesh::SolverConfiguration & solver_config,
                      const Real abs_tol,
                      const bool reuse_pc,
                      const Real field_relaxation = 1.0,
                      const Real min_value_limiter = std::numeric_limits<Real>::min());

  /// Aggregated storage for residuals, tolerances, and indices used in convergence checks
  struct ResidualStorage
  {
    /// (linear iterations, normalized residual) entries in the order used by NS::FV::converged()
    std::vector<std::pair<unsigned int, Real>> ns_residuals;
    /// Absolute tolerances matching ns_residuals
    std::vector<Real> ns_abs_tols;
    /// Indices of momentum equations in ns_residuals
    std::vector<std::size_t> momentum_indices;
    /// Index of the pressure equation in ns_residuals
    std::size_t pressure_index = Moose::invalid_size_t;
    /// Index of the energy equation in ns_residuals
    std::size_t energy_index = Moose::invalid_size_t;
    /// Index of the solid energy equation in ns_residuals
    std::size_t solid_energy_index = Moose::invalid_size_t;
    /// Indices of active scalar equations in ns_residuals
    std::vector<std::size_t> active_scalar_indices;
    /// Indices of turbulence surrogate equations in ns_residuals
    std::vector<std::size_t> turbulence_indices;
    /// Indices of participating media radiation equations in ns_residuals
    std::vector<std::size_t> pm_radiation_indices;
    /// This will be an initial indicator if we have something to solve.
    /// If we dont have anything we just set this to true.
    bool converged = false;
  };

  /// Runs once before the outer iterations of a solve start
  virtual void initializeSolveLoop(const SolverParams & /*solver_params*/) {}
  /// Runs at the start of every outer iteration, before the momentum predictor
  virtual void preMomentumPressureIteration(ResidualStorage & /*residual_storage*/,
                                            const SolverParams & /*solver_params*/)
  {
  }
  /// Whether the active scalars are solved after the pressure-velocity loop of each outer
  /// iteration; a derived solve that solves them elsewhere in the iteration returns false
  virtual bool shouldSolveActiveScalarsAfterFlowLoop() const { return true; }

  /**
   * Build residual/tolerance vectors and associated indices for all enabled systems.
   */
  ResidualStorage setupResidualStorage() const;

  /// Solve an equation which contains the solid energy conservation.
  std::pair<unsigned int, Real> solveSolidEnergy();

  // ************************ Momentum Eq Variables ************************ //

  /// The names of the momentum systems.
  const std::vector<SolverSystemName> & _momentum_system_names;

  /// Options for the linear solver of the momentum equation
  SIMPLESolverConfiguration _momentum_linear_control;

  /// Absolute linear tolerance for the momentum equation(s). We need to store this, because
  /// it needs to be scaled with a representative flux.
  const Real _momentum_l_abs_tol;

  /// Options which hold the petsc settings for the momentum equation
  Moose::PetscSupport::PetscOptions _momentum_petsc_options;

  /// The user-defined relaxation parameter for the momentum equation
  const Real _momentum_equation_relaxation;

  // ************************ Pressure Eq Variables ************************ //

  /// The name of the pressure system
  const SolverSystemName & _pressure_system_name;

  /// Options for the linear solver of the pressure equation
  SIMPLESolverConfiguration _pressure_linear_control;

  /// Absolute linear tolerance for the pressure equation. We need to store this, because
  /// it needs to be scaled with a representative flux.
  const Real _pressure_l_abs_tol;

  /// Options which hold the petsc settings for the pressure equation
  Moose::PetscSupport::PetscOptions _pressure_petsc_options;

  /// The user-defined relaxation parameter for the pressure variable
  const Real _pressure_variable_relaxation;

  /// If the pressure needs to be pinned
  const bool _pin_pressure;

  /// The value we want to enforce for pressure
  const Real _pressure_pin_value;

  /// The dof ID where the pressure needs to be pinned
  dof_id_type _pressure_pin_dof;

  // ************************ Energy Eq Variables ************************** //

  /// Boolean for easy check if a fluid energy system shall be solved or not
  const bool _has_energy_system;

  /// The user-defined relaxation parameter for the energy equation
  const Real _energy_equation_relaxation;

  /// Options which hold the petsc settings for the fluid energy equation
  Moose::PetscSupport::PetscOptions _energy_petsc_options;

  /// Options for the linear solver of the energy equation
  SIMPLESolverConfiguration _energy_linear_control;

  /// Absolute linear tolerance for the energy equations. We need to store this, because
  /// it needs to be scaled with a representative flux.
  const Real _energy_l_abs_tol;

  /// The user-defined relaxation parameter(s) for the energy field
  const Real _energy_field_relaxation;

  // ************************ Solid Energy Eq Variables *********************** //

  /// Boolean for easy check if a solid energy system shall be solved or not
  const bool _has_solid_energy_system;

  /// Options which hold the petsc settings for the fluid energy equation
  Moose::PetscSupport::PetscOptions _solid_energy_petsc_options;

  /// Options for the linear solver of the energy equation
  SIMPLESolverConfiguration _solid_energy_linear_control;

  /// Absolute linear tolerance for the energy equations. We need to store this, because
  /// it needs to be scaled with a representative flux.
  const Real _solid_energy_l_abs_tol;

  // ************************ Passive Scalar Variables ************************ //

  /// The names of the passive scalar systems
  const std::vector<SolverSystemName> & _passive_scalar_system_names;

  /// Boolean for easy check if a passive scalar systems shall be solved or not
  const bool _has_passive_scalar_systems;

  // The number(s) of the system(s) corresponding to the passive scalar equation(s)
  std::vector<unsigned int> _passive_scalar_system_numbers;

  /// The user-defined relaxation parameter(s) for the passive scalar equation(s)
  const std::vector<Real> _passive_scalar_equation_relaxation;

  /// Options which hold the petsc settings for the passive scalar equation(s)
  Moose::PetscSupport::PetscOptions _passive_scalar_petsc_options;

  /// Options for the linear solver of the passive scalar equation(s)
  SIMPLESolverConfiguration _passive_scalar_linear_control;

  /// Absolute linear tolerance for the passive scalar equation(s). We need to store this, because
  /// it needs to be scaled with a representative flux.
  const Real _passive_scalar_l_abs_tol;

  // ************************ Participating Media Radiation Variables ************************ //

  /// The names of the participating media radiation systems
  const std::vector<SolverSystemName> & _pm_radiation_system_names;

  /// Boolean for easy check if participating media radiation systems shall be solved or not
  const bool _has_pm_radiation_systems;

  // The number(s) of the system(s) corresponding to the participating media radiation equation(s)
  std::vector<unsigned int> _pm_radiation_system_numbers;

  /// The user-defined relaxation parameter(s) for the participating media radiation equation(s)
  const std::vector<Real> _pm_radiation_equation_relaxation;

  /// Options which hold the petsc settings for the participating media radiation equation(s)
  Moose::PetscSupport::PetscOptions _pm_radiation_petsc_options;

  /// Options for the linear solver of the participating media radiation equation(s)
  SIMPLESolverConfiguration _pm_radiation_linear_control;

  /// Absolute linear tolerance for the participating media radiation equation(s). We need to store this, because
  /// it needs to be scaled with a representative flux.
  const Real _pm_radiation_l_abs_tol;

  // ************************ Turbulence Variables ************************ //

  /// The names of the turbulence systems
  const std::vector<SolverSystemName> & _turbulence_system_names;

  /// Boolean for easy check if a turbulence scalar systems shall be solved or not
  const bool _has_turbulence_systems;

  // The number(s) of the system(s) corresponding to the turbulence equation(s)
  std::vector<unsigned int> _turbulence_system_numbers;

  /// The user-defined relaxation parameter(s) for the turbulence equation(s)
  const std::vector<Real> _turbulence_equation_relaxation;

  /// The user-defined relaxation parameter(s) for the turbulence field(s)
  std::vector<Real> _turbulence_field_relaxation;

  /// The user-defined lower limit for turbulent quantities e.g. k, eps/omega, etc..
  std::vector<Real> _turbulence_field_min_limit;

  /// Options which hold the petsc settings for the turbulence equation(s)
  Moose::PetscSupport::PetscOptions _turbulence_petsc_options;

  /// Options for the linear solver of the turbulence equation(s)
  SIMPLESolverConfiguration _turbulence_linear_control;

  /// Absolute linear tolerance for the turbulence equation(s). We need to store this, because
  /// it needs to be scaled with a representative flux.
  const Real _turbulence_l_abs_tol;

  // ************************ Iteration control **************************** //

  /// The user-defined absolute tolerance(s) for determining the convergence in momentum.
  /// If a single value is provided it is applied to all momentum components; otherwise one
  /// value per momentum system is expected.
  const std::vector<Real> _momentum_absolute_tolerance;

  /// The user-defined absolute tolerance for determining the convergence in pressure
  const Real _pressure_absolute_tolerance;

  /// The user-defined absolute tolerance for determining the convergence in energy
  const Real _energy_absolute_tolerance;

  /// The user-defined absolute tolerance for determining the convergence in solid energy
  const Real _solid_energy_absolute_tolerance;

  /// The user-defined absolute tolerance for determining the convergence in passive scalars
  const std::vector<Real> _passive_scalar_absolute_tolerance;

  /// The user-defined absolute tolerance for determining the convergence in participating media radiation
  const std::vector<Real> _pm_radiation_absolute_tolerance;

  /// The user-defined absolute tolerance for determining the convergence turbulence variables
  const std::vector<Real> _turbulence_absolute_tolerance;

  /// The maximum number of momentum-pressure iterations
  const unsigned int _num_iterations;

  /// If solve should continue if maximum number of iterations is hit
  const bool _continue_on_max_its;

  // ************************ Other Variables ****************************** //

  /// Debug parameter which allows printing the coupling and solution vectors/matrices
  const bool _print_fields;

  /// The number(s) of the system(s) corresponding to the momentum equation(s)
  std::vector<unsigned int> _momentum_system_numbers;

  /// Pointer(s) to the system(s) corresponding to the momentum equation(s)
  std::vector<LinearSystem *> _momentum_systems;

  /// How often to recompute the momentum equations preconditioner
  const unsigned int _momentum_pc_recompute_frequency;

  /// Number of momentum equations solves performed without recomputing the preconditioner
  unsigned int _momentum_pc_solve_counter;

  /// The number of the system corresponding to the pressure equation
  const unsigned int _pressure_sys_number;

  /// Reference to the linear system corresponding to the pressure equation
  LinearSystem & _pressure_system;

  /// How often (in pressure corrector solves) to recompute the pressure preconditioner. The
  /// pressure (Poisson-like) operator changes slowly between SIMPLE iterations, so reusing the
  /// preconditioner - whose setup is often the dominant cost of the pressure solve - for several
  /// iterations can substantially reduce the solve time. A value of 1 (the default) rebuilds it on
  /// every solve; a value of N rebuilds it once every N solves and reuses it in between.
  const unsigned int _pressure_pc_recompute_frequency;

  /// Number of pressure corrector solves performed without recomputing the preconditioner
  unsigned int _pressure_pc_solve_counter;

  /// The number of the system corresponding to the energy equation
  const unsigned int _energy_sys_number;

  /// Pointer to the linear system corresponding to the fluid energy equation
  LinearSystem * _energy_system;

  /// How often to recompute the energy equation preconditioner
  const unsigned int _energy_pc_recompute_frequency;

  /// Number of energy solves performed without recomputing the preconditioner
  unsigned int _energy_pc_solve_counter;

  /// The number of the system corresponding to the solid energy equation
  const unsigned int _solid_energy_sys_number;

  /// Pointer to the linear system corresponding to the solid energy equation
  LinearSystem * _solid_energy_system;

  /// How often to recompute the solid energy equation preconditioner
  const unsigned int _solid_energy_pc_recompute_frequency;

  /// Number of solid energy solves performed without recomputing the preconditioner
  unsigned int _solid_energy_pc_solve_counter;

  /// How often to recompute the passive scalar equations preconditioner
  const unsigned int _passive_scalar_pc_recompute_frequency;

  /// Number of passive scalar solves performed without recomputing the preconditioner
  unsigned int _passive_scalar_pc_solve_counter;

  /// How often to recompute the turbulence equations preconditioner
  const unsigned int _turbulence_pc_recompute_frequency;

  /// Number of turbulence equations solves performed without recomputing the preconditioner
  unsigned int _turbulence_pc_solve_counter;

  /// Pointer(s) to the system(s) corresponding to the passive scalar equation(s)
  std::vector<LinearSystem *> _passive_scalar_systems;

  /// Pointer(s) to the system(s) corresponding to the participting media radiation equation(s)
  std::vector<LinearSystem *> _pm_radiation_systems;

  /// Pointer(s) to the system(s) corresponding to the active scalar equation(s)
  std::vector<LinearSystem *> _active_scalar_systems;

  /// Pointer(s) to the system(s) corresponding to the turbulence equation(s)
  std::vector<LinearSystem *> _turbulence_systems;

  /// Pointer to the segregated RhieChow interpolation object
  RhieChowMassFlux * _rc_uo;

  /// Shortcut to every linear system that we solve for here
  std::vector<LinearSystem *> _systems_to_solve;

  /// Flags controlling which systems are actively solved (can be used with restart to freeze flow)
  const bool _should_solve_momentum;
  const bool _should_solve_pressure;
  const bool _should_solve_energy;
  const bool _should_solve_solid_energy;
  const bool _should_solve_turbulence;
  const bool _should_solve_passive_scalars;
  const bool _should_solve_active_scalars;
  const bool _should_solve_pm_radiation;

  // ************************ Active Scalar Variables ************************ //

  /// The names of the active scalar systems
  const std::vector<SolverSystemName> & _active_scalar_system_names;

  /// Boolean for easy check if a active scalar systems shall be solved or not
  const bool _has_active_scalar_systems;

  // The number(s) of the system(s) corresponding to the active scalar equation(s)
  std::vector<unsigned int> _active_scalar_system_numbers;

  /// The user-defined relaxation parameter(s) for the active scalar equation(s)
  const std::vector<Real> _active_scalar_equation_relaxation;

  /// Options which hold the petsc settings for the active scalar equation(s)
  Moose::PetscSupport::PetscOptions _active_scalar_petsc_options;

  /// Options for the linear solver of the active scalar equation(s)
  SIMPLESolverConfiguration _active_scalar_linear_control;

  /// Absolute linear tolerance for the active scalar equation(s). We need to store this, because
  /// it needs to be scaled with a representative flux.
  const Real _active_scalar_l_abs_tol;

  /// The user-defined absolute tolerance for determining the convergence in active scalars
  const std::vector<Real> _active_scalar_absolute_tolerance;

  /// How often to recompute the active scalar equations preconditioner
  const unsigned int _active_scalar_pc_recompute_frequency;

  /// Number of active scalar solves performed without recomputing the preconditioner
  unsigned int _active_scalar_pc_solve_counter;

  /// ********************** Conjugate heat transfer variables ************** //

  // Handler object for CHT problems
  NS::FV::CHTHandler _cht;
};
