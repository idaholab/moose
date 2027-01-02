//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ExternalProblem.h"
#include "PostprocessorInterface.h"
#include "SubChannelApp.h"
#include "QuadSubChannelMesh.h"
#include "SolutionHandle.h"
#include <petscdm.h>
#include <petscdmda.h>
#include <petscksp.h>
#include <petscsys.h>
#include <petscvec.h>
#include <petscsnes.h>
#include <array>
#include <limits>

class SinglePhaseFluidProperties;
class SCMFrictionClosureBase;
class SCMHTCClosureBase;
class SCMMixingClosureBase;

/**
 * Base class for the 1-phase steady-state/transient subchannel solver.
 *
 * All variables are face values stored at the axial nodes, except the diversion and turbulent
 * crossflows, the pressure drop DP and the friction factor ff, which are cell values stored at the
 * top node of their cell. Axial fluxes are evaluated from face values; terms that act over a cell
 * use face values interpolated to the cell center with the interpolation_scheme weight, or with the
 * enthalpy_interpolation_scheme weight in the enthalpy equation.
 */
class SubChannel1PhaseProblem : public ExternalProblem, public PostprocessorInterface
{
public:
  SubChannel1PhaseProblem(const InputParameters & params);
  virtual ~SubChannel1PhaseProblem();

  virtual void externalSolve() override;
  virtual void syncSolutions(Direction direction) override;
  virtual bool solverSystemConverged(const unsigned int) override;
  virtual void initialSetup() override;
  virtual void advanceState() override;
  /// Also discards the kept factorizations of the lu monolithic preconditioner so that a rejected
  /// time step is not re-solved with a factorization of the rejected solution
  virtual void restoreSolutions() override;

  const SCMHTCClosureBase * getDuctHTCClosure() const { return _duct_HTC_closure; }
  const SCMHTCClosureBase * getPinHTCClosure() const { return _pin_HTC_closure; } // optional
  const SCMFrictionClosureBase * getFrictionClosure() const { return _friction_closure; }
  Real getBulkReynoldsNumber() const { return _bulk_Re; }
  Real getBulkVelocity() const { return _bulk_V; }

  /// structure with the needed information to compute the friction factor at a specific subchannel cell
  struct FrictionStruct
  {
    unsigned int i_ch = 0;
    Real Re = 1.0;
    Real S = 0.0;
    Real w_perim = 0.0;

    FrictionStruct() = delete;
    FrictionStruct(unsigned int i_ch_, Real Re_, Real S_, Real w_perim_)
      : i_ch(i_ch_), Re(Re_), S(S_), w_perim(w_perim_)
    {
    }
  } _friction_args;

  /// structure with the needed information to compute the Nusselt number at a specific subchannel cell and heated surface
  struct NusseltStruct
  {
    Real Re = 1.0;
    Real Pr = 1.0;
    unsigned int i_pin = std::numeric_limits<unsigned int>::max(); // sentinel (duct) default
    unsigned int iz = 0;
    unsigned int i_ch = 0;

    NusseltStruct() = delete;
    NusseltStruct(Real Re_, Real Pr_, unsigned int i_pin_, unsigned int iz_, unsigned int i_ch_)
      : Re(Re_), Pr(Pr_), i_pin(i_pin_), iz(iz_), i_ch(i_ch_)
    {
    }
  } _nusselt_args;

  /// Return the added heat coming from the fuel pins
  Real getAddedHeatPin(unsigned int i_ch, unsigned int iz) const
  {
    return computeAddedHeatPin(i_ch, iz);
  }

  /// Return the added heat coming from the duct
  Real getAddedHeatDuct(unsigned int i_ch, unsigned int iz) const
  {
    return computeAddedHeatDuct(i_ch, iz);
  }

  /// Outlet pressure postprocessor value
  const PostprocessorValue & _P_out;

  /// Get outlet pressure
  const PostprocessorValue & getOutletPressure() const { return _P_out; }

  /// Non-owning pointer to fluid properties user object
  const SinglePhaseFluidProperties * _fp;

  /// Get fluid properties object
  const SinglePhaseFluidProperties * getSinglePhaseFluidProperties() const { return _fp; }

  /// Whether the flow and enthalpy equations are solved implicitly
  bool isImplicit() const { return _implicit_bool; }

  /// Interpolate a face value of the enthalpy equation from its top and bottom nodes with the
  /// enthalpy interpolation scheme
  PetscScalar interpolateEnthalpyFaceValue(PetscScalar topValue, PetscScalar botValue) const
  {
    const PetscScalar alpha = computeInterpolationCoefficients(_enthalpy_interpolation_scheme, 0.0);
    return alpha * botValue + (1.0 - alpha) * topValue;
  }

protected:
  /// Pure virtual: daughters provide different implementations
  virtual Real computeAddedHeatPin(unsigned int i_ch, unsigned int iz) const = 0;

  /// Non-pure: implemented in the base (or override in a child if needed)
  virtual Real computeAddedHeatDuct(unsigned int i_ch, unsigned int iz) const;

  /// Computes diversion crossflow per gap for block iblock
  void computeWijFromSolve(int iblock);
  /// Computes net diversion crossflow per channel for block iblock
  void computeSumWij(int iblock);
  /// Computes mass flow per channel for block iblock
  void computeMdot(int iblock);
  /// Computes turbulent crossflow per gap for block iblock
  void computeWijPrime(int iblock);
  /// Computes and validates the turbulent mixing parameter
  Real computeMixingParameter(unsigned int i_gap, unsigned int iz) const;
  /// Computes and validates the sweep-flow mixing parameter
  Real computeSweepFlowMixingParameter(unsigned int i_gap, unsigned int iz) const;
  /// Computes Pressure Drop per channel for block iblock
  void computeDP(int iblock);
  /// Computes Pressure per channel for block iblock
  void computeP(int iblock);
  /// Computes and relaxes Enthalpy per channel for block iblock
  void computeh(int iblock);
  /// Solves the enthalpy conservation equation for block iblock
  virtual void solveh(int iblock) = 0;
  /// Relaxes the enthalpy of block iblock against its values before the enthalpy update
  /// @param h_old The block enthalpy before the update, ordered by axial level then channel
  void relaxh(int iblock, const std::vector<Real> & h_old);
  /// Computes Temperature per channel for block iblock from the enthalpy
  /// @return The normalized norm of (T - T_prev) divided by h_relaxation, so that the measure
  /// approximates the unrelaxed temperature change and h_relaxation does not redefine T_tol
  Real computeT(int iblock);
  /// Returns the values of a solution field at axial levels first_node to last_node (inclusive),
  /// ordered by axial level then channel
  std::vector<Real> saveValues(const SolutionHandle & solution,
                               unsigned int first_node,
                               unsigned int last_node) const;
  /// Computes Density per channel for block iblock
  void computeRho(int iblock);
  /// Computes Viscosity per channel for block iblock
  void computeMu(int iblock);
  /// Computes Residual Matrix based on the lateral momentum conservation equation for block iblock
  void computeWijResidual(int iblock);
  /// Function that computes the width of the duct cell that the peripheral subchannel i_ch sees
  virtual Real getSubChannelPeripheralDuctWidth(unsigned int i_ch) const = 0;
  /// Computes Residual Vector based on the lateral momentum conservation equation for block iblock & updates flow variables based on current crossflow solution
  libMesh::DenseVector<Real> residualFunction(int iblock, libMesh::DenseVector<Real> solution);
  /// Computes solution of nonlinear equation using snes and provided a residual in a formFunction
  PetscErrorCode petscSnesSolver(int iblock,
                                 const libMesh::DenseVector<Real> & solution,
                                 libMesh::DenseVector<Real> & root);
  /// This is the residual Vector function in a form compatible with the SNES PETC solvers
  friend PetscErrorCode formFunction(SNES snes, Vec x, Vec f, void * ctx);

  /// Computes implicit solve using PetSc
  PetscErrorCode implicitPetscSolve(int iblock);

  /// Monolithic linear system of one axial block, kept across monolithic solves and time steps so
  /// that each solve only refreshes its values and can reuse its preconditioner
  struct MonolithicSystem
  {
    /// Number of fields: mass flow, pressure, and crossflow
    static constexpr PetscInt n_fields = 3;
    /// Blocks of the nested matrix, row-major by equation (mass conservation, axial momentum, cross
    /// momentum) and field; NULL blocks are zero
    std::array<Mat, n_fields * n_fields> blocks{};
    /// Index sets of the fields, shared by the matrix rows and columns, the field split, and the
    /// contiguous vectors
    std::array<IS, n_fields> field_is{};
    /// Nested matrix of the blocks
    Mat A = NULL;
    /// Contiguous right-hand side and solution
    Vec b = NULL;
    Vec x = NULL;
    /// FGMRES solver with the monolithic preconditioner; NULL until the first solve
    KSP ksp = NULL;
  };

  /**
   * Create the blocks, index sets, nested matrix, and vectors of a monolithic system
   * @param sys the system to set up
   * @param sources the member matrices the blocks copy, row-major as the blocks
   * @param rhs the right-hand side of each equation, whose sizes define the fields
   */
  PetscErrorCode createMonolithicMatrix(
      MonolithicSystem & sys,
      const std::array<Mat, MonolithicSystem::n_fields * MonolithicSystem::n_fields> & sources,
      const std::array<Vec, MonolithicSystem::n_fields> & rhs);

  /// Create and configure the solver and preconditioner of a monolithic system whose matrix holds
  /// the values of the first solve
  PetscErrorCode createMonolithicSolver(MonolithicSystem & sys);

  /// Destroy the PETSc objects of a monolithic system, so that the next solve sets it up again
  PetscErrorCode destroyMonolithicSystem(MonolithicSystem & sys);

  /**
   * Add the pseudo-time damping added_K_ij (Wij - Wij_iter) to the cross-momentum equation of the
   * monolithic solve, M_ww Wij + M_wp P + added_K_ij (Wij - Wij_iter) = b_w, where Wij is the
   * crossflow the monolithic solve computes and Wij_iter the crossflow of the current outer
   * iterate. Each gap is damped by its crossflow inertia over a pseudo-time step, added_K_ij = L_ij
   * S_ij rho* / dtau, which makes each monolithic solve a step of pseudo-transient continuation: it
   * keeps the monolithic linear solve well conditioned, and the term vanishes at the fixed point
   * Wij = Wij_iter, so it does not change the converged solution. The step grows from
   * crossflow_pseudo_time_step as the cross-momentum residual decreases (switched evolution
   * relaxation), so the damping vanishes as the outer iteration converges.
   * @param M_ww          cross-momentum block acting on the crossflow; added_K_ij is added to its
   *                      diagonal
   * @param M_wp          cross-momentum block acting on the pressure
   * @param b_w           cross-momentum right-hand side; added_K_ij Wij_iter is added to it
   * @param Wij_iter      crossflow at the current outer iterate
   * @param iblock        axial block
   * @param inv_dtau      inverse of the pseudo-time step applied
   */
  PetscErrorCode addCrossflowDamping(
      Mat M_ww, Mat M_wp, Vec b_w, Vec Wij_iter, int iblock, PetscScalar & inv_dtau);

  /**
   * Add the damping of the inverse pseudo-time step inv_dtau to the cross-momentum equation:
   * inv_dtau L_ij S_ij rho* on the diagonal of M_ww and inv_dtau L_ij S_ij rho* Wij_iter on b_w
   */
  PetscErrorCode shiftCrossflowDamping(Mat M_ww, Vec b_w, Vec Wij_iter, PetscScalar inv_dtau);

  /// Function to initialize the solution & geometry fields
  virtual void initializeSolution() = 0;
  /// Detects whether pin diameter or duct displacement fields require geometry recalculation
  void detectDeformation();
  /// Computes the assembly bulk Reynolds number from inlet flow conditions
  void computeBulkReynoldsNumber();

  /// Weight of the bottom value in the cell-center value of the given scheme, given the Peclet
  /// number
  PetscScalar computeInterpolationCoefficients(const MooseEnum & scheme, PetscScalar Peclet) const;
  /// Functions that computes the interpolation scheme given the Peclet number
  PetscScalar computeInterpolationCoefficients(PetscScalar Peclet = 0.0) const;
  PetscScalar
  computeInterpolatedValue(PetscScalar topValue, PetscScalar botValue, PetscScalar Peclet = 0.0);
  /// Cell-center interpolation weight of the enthalpy equation in cell iz of channel i_ch, from
  /// the cell Peclet number mdot Dh cp / (k S) for the exponential scheme
  PetscScalar computeEnthalpyInterpolationWeight(unsigned int i_ch, unsigned int iz);

  /// inline function that is used to define the gravity direction
  Real computeGravityDir(const MooseEnum & dir) const
  {
    switch (dir)
    {
      case 0: // counter_flow
        return 1.0;
      case 1: // co_flow
        return -1.0;
      case 2: // none
        return 0.0;
      default:
        mooseError(name(), ": Invalid gravity direction: expected counter_flow, co_flow, or none");
    }
  }

  /**
   * Solve a linear system (A * x = rhs) with a simple PCJACOBI KSP and populate the
   * enthalpy solution into _h_soln for nodes [first_node, last_node].
   *
   * Uses member tolerances (_rtol, _atol, _dtol, _maxit), mesh (_subchannel_mesh),
   * channel count (_n_channels), and error/solution handles (mooseError, _h_soln).
   *
   * @param A            PETSc matrix (operators)
   * @param rhs          PETSc vector (right-hand side)
   * @param first_node   inclusive start axial node index
   * @param last_node    inclusive end axial node index
   * @param ksp_prefix   options prefix for KSP (e.g. "scm_enthalpy_"), may be nullptr
   */
  PetscErrorCode solveAndPopulateEnthalpy(
      Mat A, Vec rhs, unsigned int first_node, unsigned int last_node, const char * ksp_prefix);

  /**
   * Add the term matrices to a system matrix that was zeroed beforehand. The first call determines
   * the nonzero pattern of the sum; later calls add into that pattern instead of rebuilding the
   * matrix, which gives the same entries.
   */
  PetscErrorCode addTermMatrices(Mat system, const std::vector<Mat> & terms, bool & pattern_set);

  PetscErrorCode cleanUp();
  SubChannelMesh & _subchannel_mesh;
  /// number of axial blocks
  unsigned int _n_blocks;
  libMesh::DenseMatrix<Real> _DP;
  libMesh::DenseMatrix<Real> & _Wij;
  libMesh::DenseMatrix<Real> & _Wij_old;
  libMesh::DenseMatrix<Real> _WijPrime;
  libMesh::DenseMatrix<Real> _Wij_residual_matrix;
  const Real _g_grav;
  const Real & _kij;
  unsigned int _n_cells;
  unsigned int _n_gaps;
  unsigned int _n_pins;
  unsigned int _n_channels;
  unsigned int _block_size;
  /// axial location of nodes
  std::vector<Real> _z_grid;
  Real _one;
  /// Flag that activates or deactivates the transient parts of the equations we solve by multiplication
  Real _TR;
  /// Flag that activates or deactivates the calculation of density
  const bool _compute_density;
  /// Flag that activates or deactivates the calculation of viscosity
  const bool _compute_viscosity;
  /// Flag that informs if we need to solve the Enthalpy/Temperature equations or not
  const bool _compute_power;
  /// Flag that informs if there is a pin mesh or not
  const bool _pin_mesh_exist;
  /// Flag that informs if there is a duct mesh or not
  const bool _duct_mesh_exist;
  /// Variable that informs whether we exited external solve with a converged solution or not
  bool _converged;
  /// Assembly bulk Reynolds number
  Real _bulk_Re;
  /// Assembly bulk velocity
  Real _bulk_V;
  /// Whether the time integrator has been checked for consistency with the implementation
  bool _time_integrator_checked = false;
  /// Time step
  Real _dt;
  /// Turbulent modeling parameter used in axial momentum equation
  Real _CT;
  /// Convergence tolerance for the pressure loop in external solve
  const Real & _P_tol;
  /// Maximum number of pressure iterations; zero selects the solver's existing automatic limit
  const int & _P_maxit;
  /// Convergence tolerance for the temperature loop in internal solve
  const Real & _T_tol;
  /// Maximum iterations for the inner temperature loop
  const int & _T_maxit;
  /// Relaxation factor for enthalpy updates in the inner thermal-hydraulic iteration
  const Real & _h_relaxation;
  /// Number of enthalpy, temperature, and property updates performed per flow solve
  const unsigned int & _enthalpy_subcycles;
  /// Equation relaxation factor for mass flow rate in the monolithic solve
  const Real & _mass_flow_equation_relaxation;
  /// Equation relaxation factor for pressure in the monolithic solve
  const Real & _pressure_equation_relaxation;
  /// Equation relaxation factor for crossflow in the monolithic solve
  const Real & _crossflow_equation_relaxation;
  /// Relaxation factor for mass flow rate updates in the monolithic solve
  const Real & _mass_flow_relaxation;
  /// Relaxation factor for pressure updates in the monolithic solve
  const Real & _pressure_relaxation;
  /// Relaxation factor for crossflow updates in the monolithic solve
  const Real & _crossflow_relaxation;
  /// The relative convergence tolerance, (relative decrease) for the ksp linear solver
  const PetscReal & _rtol;
  /// The absolute convergence tolerance for the ksp linear solver
  const PetscReal & _atol;
  /// The divergence tolerance for the ksp linear solver
  const PetscReal & _dtol;
  /// The maximum number of iterations to use for the ksp linear solver
  const PetscInt _maxit;
  /// Restart length of the FGMRES solver of the monolithic flow system
  const PetscInt _monolithic_gmres_restart;
  /// Largest number of FGMRES iterations of a monolithic solve before it is retried with more damping
  const PetscInt _monolithic_retry_maxit;
  /// Initial pseudo-time step of the crossflow damping
  const Real & _crossflow_pseudo_time_step;
  /// Whether the crossflow of the monolithic solve is damped with a pseudo-time derivative
  const bool _crossflow_pseudo_time_damping;
  /// Preconditioner of the monolithic flow system
  const MooseEnum _monolithic_preconditioner;
  /// FGMRES iteration count of a monolithic solve above which the next solve of the block
  /// rebuilds the preconditioner
  const PetscInt _monolithic_refactor_iterations;
  /// The interpolation method used in constructing the systems
  const MooseEnum _interpolation_scheme;
  /// The interpolation method of the enthalpy equation, interpolation_scheme unless set
  const MooseEnum _enthalpy_interpolation_scheme;
  /// The direction of gravity
  const MooseEnum _gravity_direction;
  const Real _dir_grav;
  /// Flag to define the usage of a implicit or explicit solution
  const bool _implicit_bool;
  /// Segregated solve
  const bool _segregated_bool;
  /// Boolean to printout information related to subchannel solve
  const bool _verbose_subchannel;
  /// Flag that activates the effect of deformation (pin/duct) based on the auxvalues for displacement, Dpin
  bool _deformation = false;
  /// Friction closure object
  const SCMFrictionClosureBase * _friction_closure;
  /// Turbulent Mixing closure object
  const SCMMixingClosureBase * _mixing_closure;
  /// HTC closure objects
  const SCMHTCClosureBase * _pin_HTC_closure;
  const SCMHTCClosureBase * _duct_HTC_closure;

  /// Solutions handles and link to TH tables properties. All variables are stored on the axial
  /// nodes, which are the faces of the axial cells: cell k spans nodes k-1 and k. A face value is
  /// the value at that node; a cell value belongs to cell k and is stored at its top node k
  /// Mass flow rate, face value [kg/s]
  std::unique_ptr<SolutionHandle> _mdot_soln;
  /// Net diversion crossflow out of the subchannel, cell value [kg/s]
  std::unique_ptr<SolutionHandle> _SumWij_soln;
  /// Pressure relative to the outlet pressure P_out, face value [Pa]
  std::unique_ptr<SolutionHandle> _P_soln;
  /// Axial pressure drop across the cell, cell value [Pa]
  std::unique_ptr<SolutionHandle> _DP_soln;
  /// Specific enthalpy, face value [J/kg]
  std::unique_ptr<SolutionHandle> _h_soln;
  /// Temperature, face value [K]
  std::unique_ptr<SolutionHandle> _T_soln;
  /// Pin surface temperature, face value at the pin node [K]
  std::unique_ptr<SolutionHandle> _Tpin_soln;
  /// Pin diameter, face value at the pin node [m]
  std::unique_ptr<SolutionHandle> _Dpin_soln;
  /// Density, face value [kg/m^3]
  std::unique_ptr<SolutionHandle> _rho_soln;
  /// Dynamic viscosity, face value [Pa s]
  std::unique_ptr<SolutionHandle> _mu_soln;
  /// Flow area, face value [m^2]
  std::unique_ptr<SolutionHandle> _S_flow_soln;
  /// Wetted perimeter, face value [m]
  std::unique_ptr<SolutionHandle> _w_perim_soln;
  /// Linear heat rate of the pin, face value at the pin node [W/m]
  std::unique_ptr<SolutionHandle> _q_prime_soln;
  /// Duct heat flux, face value at the duct node [W/m^2]. Only used for ducted assemblies
  std::unique_ptr<SolutionHandle> _duct_heat_flux_soln;
  /// Duct surface temperature, face value at the duct node [K]. Only used for ducted assemblies
  std::unique_ptr<SolutionHandle> _Tduct_soln;
  /// Duct displacement, face value [m]
  std::unique_ptr<SolutionHandle> _displacement_soln;
  /// Darcy friction factor, cell value [-]
  std::unique_ptr<SolutionHandle> _ff_soln;
  /// Heat transfer coefficient at the pin surface, face value [W/(m^2 K)]
  std::unique_ptr<SolutionHandle> _HTC_soln;

  /// Petsc Functions
  inline PetscErrorCode createPetscVector(Vec & v, PetscInt n)
  {
    PetscFunctionBegin;
    LibmeshPetscCall(VecCreate(PETSC_COMM_SELF, &v));
    LibmeshPetscCall(PetscObjectSetName((PetscObject)v, "Solution"));
    LibmeshPetscCall(VecSetSizes(v, PETSC_DECIDE, n));
    LibmeshPetscCall(VecSetFromOptions(v));
    LibmeshPetscCall(VecZeroEntries(v));
    PetscFunctionReturn(LIBMESH_PETSC_SUCCESS);
  }

  inline PetscErrorCode createPetscMatrix(Mat & M, PetscInt n, PetscInt m)
  {
    PetscFunctionBegin;
    LibmeshPetscCall(MatCreate(PETSC_COMM_SELF, &M));
    LibmeshPetscCall(MatSetSizes(M, PETSC_DECIDE, PETSC_DECIDE, n, m));
    LibmeshPetscCall(MatSetFromOptions(M));
    LibmeshPetscCall(MatSetUp(M));
    PetscFunctionReturn(LIBMESH_PETSC_SUCCESS);
  }

  template <class T>
  PetscErrorCode populateVectorFromDense(Vec & x,
                                         const T & solution,
                                         const unsigned int first_axial_level,
                                         const unsigned int last_axial_level,
                                         const unsigned int cross_dimension);
  template <class T>
  PetscErrorCode populateDenseFromVector(const Vec & x,
                                         T & solution,
                                         const unsigned int first_axial_level,
                                         const unsigned int last_axial_level,
                                         const unsigned int cross_dimension);
  template <class T>
  PetscErrorCode populateVectorFromHandle(Vec & x,
                                          const T & solution,
                                          const unsigned int first_axial_level,
                                          const unsigned int last_axial_level,
                                          const unsigned int cross_dimension);
  template <class T>
  PetscErrorCode populateSolutionChan(const Vec & x,
                                      T & solution,
                                      const unsigned int first_axial_level,
                                      const unsigned int last_axial_level,
                                      const unsigned int cross_dimension);

  //// Matrices and vectors to be used in implicit assembly
  /// Mass conservation
  /// Mass conservation - sum of cross fluxes
  Mat _mc_sumWij_mat;
  Vec _Wij_vec;
  Vec _prod;
  Vec _prodp;
  /// Mass conservation - axial convection
  Mat _mc_axial_convection_mat;
  Vec _mc_axial_convection_rhs;
  /// Mass conservation - pressure derivative of transient density
  Mat _mc_density_pressure_mat;

  /// Axial momentum
  /// Axial momentum conservation - compute turbulent cross fluxes
  Mat _amc_turbulent_cross_flows_mat;
  Vec _amc_turbulent_cross_flows_rhs;
  /// Axial momentum conservation - time derivative
  Mat _amc_time_derivative_mat;
  Vec _amc_time_derivative_rhs;
  /// Axial momentum conservation - advective (Eulerian) derivative
  Mat _amc_advective_derivative_mat;
  Vec _amc_advective_derivative_rhs;
  /// Axial momentum conservation - cross flux derivative
  Mat _amc_cross_derivative_mat;
  Vec _amc_cross_derivative_rhs;
  /// Axial momentum conservation - friction force
  Mat _amc_friction_force_mat;
  Vec _amc_friction_force_rhs;
  /// Axial momentum conservation - buoyancy force
  /// No implicit matrix
  Vec _amc_gravity_rhs;
  /// Axial momentum conservation - pressure force
  Mat _amc_pressure_force_mat;
  Vec _amc_pressure_force_rhs;
  /// Axial momentum system matrix
  Mat _amc_sys_mdot_mat;
  Vec _amc_sys_mdot_rhs;

  /// Cross momentum
  /// Cross momentum conservation - time derivative
  Mat _cmc_time_derivative_mat;
  Vec _cmc_time_derivative_rhs;
  /// Cross momentum conservation - advective (Eulerian) derivative
  Mat _cmc_advective_derivative_mat;
  Vec _cmc_advective_derivative_rhs;
  /// Crossflow inertia L_ij S_ij rho* of each gap of the block, the coefficient of the
  /// pseudo-time derivative of the crossflow damping
  Vec _cmc_pseudo_time_inertia;
  /// Cross momentum conservation - friction force
  Mat _cmc_friction_force_mat;
  Vec _cmc_friction_force_rhs;
  /// Cross momentum conservation - pressure force
  Mat _cmc_pressure_force_mat;
  Vec _cmc_pressure_force_rhs;
  /// Lateral momentum system matrix
  Mat _cmc_sys_Wij_mat;
  Vec _cmc_sys_Wij_rhs;

  /// Enthalpy
  /// Enthalpy conservation - time derivative
  Mat _hc_time_derivative_mat;
  Vec _hc_time_derivative_rhs;
  /// Enthalpy conservation - advective (Eulerian) derivative;
  Mat _hc_advective_derivative_mat;
  Vec _hc_advective_derivative_rhs;
  /// Enthalpy conservation - cross flux derivative
  Mat _hc_cross_derivative_mat;
  Vec _hc_cross_derivative_rhs;
  /// Enthalpy conservation - source and sink
  Vec _hc_added_heat_rhs;
  /// System matrices
  Mat _hc_sys_h_mat;
  Vec _hc_sys_h_rhs;

  /// Whether the nonzero patterns of the assembled system matrices have been established
  bool _amc_sys_mdot_pattern_set = false;
  bool _cmc_sys_Wij_pattern_set = false;
  bool _hc_sys_h_pattern_set = false;
  /// Maximum pressure fixed-point update before solution relaxation over the blocks
  Real _pressure_fixed_point_error = 1.0;
  /// Per-block largest cross-momentum residual norm of the solve, which scales the crossflow
  /// damping in the monolithic solve
  std::vector<Real> _crossflow_residual_ref;
  /// Per-block factor, raised after monolithic linear-solve failures, that divides the crossflow
  /// pseudo-time step and so delays its growth
  std::vector<Real> _crossflow_pseudo_time_step_reduction;
  /// Monolithic system of each axial block
  std::vector<MonolithicSystem> _monolithic_systems;
  /// Number of monolithic linear-solve retries, each halving the crossflow pseudo-time step
  static constexpr unsigned int _max_crossflow_retries = 8;
  /// Cap on the pseudo-time step reduction: the reduction one fully retried monolithic solve provides
  static constexpr Real _max_crossflow_pseudo_time_step_reduction = 1 << _max_crossflow_retries;

public:
  static InputParameters validParams();
};

template <class T>
PetscErrorCode
SubChannel1PhaseProblem::populateDenseFromVector(const Vec & x,
                                                 T & loc_solution,
                                                 const unsigned int first_axial_level,
                                                 const unsigned int last_axial_level,
                                                 const unsigned int cross_dimension)
{
  PetscScalar * xx;

  PetscFunctionBegin;
  LibmeshPetscCall(VecGetArray(x, &xx));
  for (const auto iz : make_range(first_axial_level, last_axial_level + 1))
  {
    unsigned int iz_ind = iz - first_axial_level;
    for (const auto i_l : make_range(cross_dimension))
    {
      loc_solution(i_l, iz) = xx[iz_ind * cross_dimension + i_l];
    }
  }
  LibmeshPetscCall(VecRestoreArray(x, &xx));

  PetscFunctionReturn(LIBMESH_PETSC_SUCCESS);
}

template <class T>
PetscErrorCode
SubChannel1PhaseProblem::populateVectorFromHandle(Vec & x,
                                                  const T & loc_solution,
                                                  const unsigned int first_axial_level,
                                                  const unsigned int last_axial_level,
                                                  const unsigned int cross_dimension)
{
  PetscScalar * xx;

  PetscFunctionBegin;
  LibmeshPetscCall(VecGetArray(x, &xx));
  for (const auto iz : make_range(first_axial_level, last_axial_level + 1))
  {
    unsigned int iz_ind = iz - first_axial_level;
    for (const auto i_l : make_range(cross_dimension))
    {
      auto * loc_node = _subchannel_mesh.getChannelNode(i_l, iz);
      xx[iz_ind * cross_dimension + i_l] = loc_solution(loc_node);
    }
  }
  LibmeshPetscCall(VecRestoreArray(x, &xx));

  PetscFunctionReturn(LIBMESH_PETSC_SUCCESS);
}

template <class T>
PetscErrorCode
SubChannel1PhaseProblem::populateVectorFromDense(Vec & x,
                                                 const T & loc_solution,
                                                 const unsigned int first_axial_level,
                                                 const unsigned int last_axial_level,
                                                 const unsigned int cross_dimension)
{
  PetscScalar * xx;
  PetscFunctionBegin;
  LibmeshPetscCall(VecGetArray(x, &xx));
  for (const auto iz : make_range(first_axial_level, last_axial_level + 1))
  {
    unsigned int iz_ind = iz - first_axial_level;
    for (const auto i_l : make_range(cross_dimension))
    {
      xx[iz_ind * cross_dimension + i_l] = loc_solution(i_l, iz);
    }
  }
  LibmeshPetscCall(VecRestoreArray(x, &xx));
  PetscFunctionReturn(LIBMESH_PETSC_SUCCESS);
}

template <class T>
PetscErrorCode
SubChannel1PhaseProblem::populateSolutionChan(const Vec & x,
                                              T & loc_solution,
                                              const unsigned int first_axial_level,
                                              const unsigned int last_axial_level,
                                              const unsigned int cross_dimension)
{
  PetscScalar * xx;
  PetscFunctionBegin;
  LibmeshPetscCall(VecGetArray(x, &xx));
  Node * loc_node;
  for (const auto iz : make_range(first_axial_level, last_axial_level + 1))
  {
    unsigned int iz_ind = iz - first_axial_level;
    for (const auto i_l : make_range(cross_dimension))
    {
      loc_node = _subchannel_mesh.getChannelNode(i_l, iz);
      loc_solution.set(loc_node, xx[iz_ind * cross_dimension + i_l]);
    }
  }
  // Every VecGetArray needs a matching VecRestoreArray, which advances the object state of x so
  // that cached values such as norms are recomputed, and for device vector types marks the host
  // array as the current copy
  LibmeshPetscCall(VecRestoreArray(x, &xx));
  PetscFunctionReturn(LIBMESH_PETSC_SUCCESS);
}
