//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ViscoplasticityStressUpdateBase.h"
#include "SingleVariableReturnMappingSolution.h"

/**
 * Spherical LPS porous viscoplasticity with porosity solved as a local constitutive unknown.
 *
 * Matrix hydrostatic stress p, equivalent stress q, and porosity f are advanced simultaneously
 * using an analytical local Jacobian. Derived classes with N > 1 pore-porosity populations may
 * advance (p,q,f_1,...,f_N) instead while retaining one common matrix creep response. Optional
 * linear porosity corrections to the isotropic Young's modulus and Poisson's ratio are evaluated at
 * the current local porosity so elastic softening participates in the same constitutive solve.
 * Derived models specialize the pore-pressure closure and accepted-state bookkeeping.
 */
template <bool is_ad, unsigned int N>
class PorousViscoplasticityStressUpdateTempl
  : public ViscoplasticityStressUpdateBaseTempl<is_ad>,
    public SingleVariableReturnMappingSolutionTempl<is_ad>
{
public:
  static InputParameters validParams();

  PorousViscoplasticityStressUpdateTempl(const InputParameters & parameters);

  enum class SubsteppingType
  {
    NONE,
    INCREMENT_BASED
  };

  /** The spherical LPS porous constitutive response is isotropic. */
  bool isIsotropic() override { return true; }

  /** Return a full non-AD tangent for both one-step and substepped integration. */
  TangentCalculationMethod getTangentCalculationMethod() override;
  /** Limit the global step using the admitted constrained inelastic increment. */
  Real computeTimeStepLimit() override;
  void updateState(
      GenericRankTwoTensor<is_ad> & strain_increment,
      GenericRankTwoTensor<is_ad> & inelastic_strain_increment,
      const GenericRankTwoTensor<is_ad> & rotation_increment,
      GenericRankTwoTensor<is_ad> & stress_new,
      const RankTwoTensor & stress_old,
      const GenericRankFourTensor<is_ad> & elasticity_tensor,
      const RankTwoTensor & elastic_strain_old,
      bool compute_full_tangent_operator = false,
      RankFourTensor & tangent_operator = StressUpdateBaseTempl<is_ad>::_identityTensor) override;
  void updateStateSubstep(
      GenericRankTwoTensor<is_ad> & strain_increment,
      GenericRankTwoTensor<is_ad> & inelastic_strain_increment,
      const GenericRankTwoTensor<is_ad> & rotation_increment,
      GenericRankTwoTensor<is_ad> & stress_new,
      const RankTwoTensor & stress_old,
      const GenericRankFourTensor<is_ad> & elasticity_tensor,
      const RankTwoTensor & elastic_strain_old,
      bool compute_full_tangent_operator = false,
      RankFourTensor & tangent_operator = StressUpdateBaseTempl<is_ad>::_identityTensor) override;
  bool substeppingCapabilityEnabled() override { return _use_substepping != SubsteppingType::NONE; }
  bool substeppingCapabilityRequested() override { return substeppingCapabilityEnabled(); }
  void initQpStatefulProperties() override;
  void propagateQpStatefulProperties() override;
  void resetIncrementalMaterialProperties() override;

  GenericReal<is_ad>
  minimumPermissibleValue(const GenericReal<is_ad> & effective_trial_stress) const override;

  GenericReal<is_ad>
  maximumPermissibleValue(const GenericReal<is_ad> & effective_trial_stress) const override;
  Real
  computeReferenceResidual(const GenericReal<is_ad> & effective_trial_stress,
                           const GenericReal<is_ad> & scalar_effective_inelastic_strain) override;

protected:
  /** One Norton-type creep mechanism and its exponent-dependent porous gauge-surface factor. */
  struct CreepLaw
  {
    const GenericMaterialProperty<Real, is_ad> * coefficient = nullptr;
    Real power = 1.0;
    Real power_factor = 0.0;
  };

  /** Value and first two derivatives of the LPS hydrostatic function H(M). */
  template <typename T>
  struct LpsH
  {
    T value = 1.0;
    T first = 0.0;
    T second = 0.0;
  };

  /**
   * Population term Z(M) = H(M) + alpha / H(M), M = |p_eff| / Lambda, of the LPS gauge surface and
   * its partial derivatives with respect to Lambda and the signed effective pressure p_eff.
   */
  struct LpsPopulationTerms
  {
    GenericReal<is_ad> Z = 0.0;
    GenericReal<is_ad> Z_lambda = 0.0;
    GenericReal<is_ad> Z_p = 0.0;
    GenericReal<is_ad> Z_lambdalambda = 0.0;
    GenericReal<is_ad> Z_lambdap = 0.0;
    GenericReal<is_ad> Z_pp = 0.0;
  };

  static_assert(N >= 1, "The porous LPS model requires at least one pore population.");

  /// One value per active pore population. A local solve advances M = 1 or M = N populations.
  template <std::size_t M>
  using PopulationState = std::array<GenericReal<is_ad>, M>;
  using PorePorosityState = PopulationState<N>;

  /// Number of local unknowns (p, q, f_0, ..., f_{M-1}) for M active pore populations.
  template <std::size_t M>
  static constexpr unsigned int LOCAL_SYSTEM_SIZE = 2 + M;

  /// Sum over pore populations, e.g. total porosity from the population porosities.
  template <std::size_t M>
  static GenericReal<is_ad> populationSum(const PopulationState<M> & values);
  /// Whether any pore-population lower bound is active.
  template <std::size_t M>
  static bool anyFloorActive(const std::array<bool, M> & floor_active);

  /** First and second partial derivatives of the LPS gauge residual for M pore populations. */
  template <std::size_t M>
  struct LpsDerivatives
  {
    GenericReal<is_ad> F_lambda = 0.0;
    GenericReal<is_ad> F_p = 0.0;
    GenericReal<is_ad> F_q = 0.0;
    PopulationState<M> F_porosity{};

    GenericReal<is_ad> F_lambdalambda = 0.0;
    GenericReal<is_ad> F_lambdap = 0.0;
    GenericReal<is_ad> F_lambdaq = 0.0;
    PopulationState<M> F_lambdaporosity{};
    GenericReal<is_ad> F_pp = 0.0;
    PopulationState<M> F_pporosity{};

    PopulationState<M> population_F_p{};
    PopulationState<M> population_F_lambdap{};
    PopulationState<M> population_F_pp{};
    std::array<PopulationState<M>, M> population_F_pporosity{};
  };

  /** LPS response split into the volumetric increments carried by each pore population. */
  template <std::size_t M>
  struct LpsCreepResponse
  {
    GenericRankTwoTensor<is_ad> inelastic_strain_increment;
    GenericReal<is_ad> effective_inelastic_strain_increment = 0.0;
    PopulationState<M> population_volumetric_strain_increment{};
    std::array<GenericRankTwoTensor<is_ad>, LOCAL_SYSTEM_SIZE<M>> dinelastic_dx{};
    std::array<std::array<GenericReal<is_ad>, LOCAL_SYSTEM_SIZE<M>>, M> dpopulation_volumetric_dx{};
  };

  /** Value-only result of applying pore-population lower bounds. */
  template <std::size_t M>
  struct PopulationProjection
  {
    PopulationState<M> population_volumetric_increment{};
    /// 1 - D_A, where D_A is the summed dilution coefficient of the active populations.
    GenericReal<is_ad> active_denominator = 1.0;
  };

  /** One pore population's share of total porosity and hydrostatic driving stress. */
  struct HydrostaticStressPopulation
  {
    /// Share f_i / f of total porosity; 1 in a one-population state.
    GenericReal<is_ad> fraction = 1.0;
    GenericReal<is_ad> effective_hydro_stress = 0.0;
    /**
     * Derivatives with respect to the porosity unknowns of the local solve: the pore-population
     * porosities, or total porosity (entry 0) in a one-population solve.
     */
    PorePorosityState deffective_hydro_dporosity{};
  };

  /** Hydrostatic driving state for the pore populations of one local solve. */
  struct HydrostaticStressState
  {
    std::array<HydrostaticStressPopulation, N> populations{};
    unsigned int population_count = 1;

    /** One-population state with pressure p_eff and derivative dp_eff/df. */
    static HydrostaticStressState onePopulation(const GenericReal<is_ad> & effective_hydro_stress,
                                                const GenericReal<is_ad> & deffective_hydro_df);
  };

  /**
   * Evaluate the hydrostatic driving stress for one local (p,f) state of the one-population
   * solve.
   *
   * The default adds additional_porosity_pressure, when supplied, and treats that property as
   * independent of the local porosity unknown. Derived models may provide a porosity-dependent
   * pressure closure and its analytical derivative.
   */
  virtual HydrostaticStressState
  evaluateHydrostaticStress(const GenericReal<is_ad> & matrix_hydro_stress,
                            const GenericReal<is_ad> & porosity) const;

  /**
   * True when the local solve advances all N pore-population porosities; otherwise it advances
   * total porosity through the one-population hooks.
   */
  virtual bool solveAllPorePopulations() const { return false; }

  /** Return beginning-of-substep pore-population porosities whose sum is total porosity. */
  virtual PorePorosityState porePorosityState(const GenericReal<is_ad> & total_porosity) const;

  /** Return the lower bound for one pore population. */
  virtual GenericReal<is_ad> porePorosityFloor(unsigned int population_index,
                                               const PorePorosityState & pore_porosity_begin) const;

  /** Apply the active pore-population porosity floors to the volumetric LPS increments. */
  template <std::size_t M>
  static PopulationProjection<M> projectPopulationVolumetricIncrement(
      const PopulationState<M> & unconstrained_population_volumetric_increment,
      const PopulationState<M> & pore_porosity_begin,
      const PopulationState<M> & porosity_floor,
      const PopulationState<M> & dilution_coefficient,
      const std::array<bool, M> & floor_active);

  /**
   * Evaluate the N-population pressure closure, the population fractions, and the pressure
   * derivatives with respect to the pore-population porosities. The default applies the
   * one-population closure of total porosity to every population.
   */
  virtual HydrostaticStressState
  evaluatePorePopulationHydrostaticStress(const GenericReal<is_ad> & matrix_hydro_stress,
                                          const PorePorosityState & pore_porosity) const;

  /** Commit one converged pore-population state. */
  virtual void
  porePorosityStateAccepted(const GenericRankTwoTensor<is_ad> & inelastic_strain_increment,
                            const PorePorosityState & pore_porosity);

  /** Validate pore-population fractions and pressure states before constitutive use. */
  void validateHydrostaticStressState(const HydrostaticStressState & state,
                                      const char * stage) const;

  /** Optional porosity waypoint used only to globalize an upward reduced solve. */
  virtual std::optional<Real> reducedPorositySearchTarget() const { return std::nullopt; }

  /** Hook called once after a converged local porosity state has been committed. */
  virtual void
  porosityStateAccepted(const GenericRankTwoTensor<is_ad> & /*inelastic_strain_increment*/,
                        const GenericReal<is_ad> & /*porosity*/)
  {
  }

  /**
   * Whether the generic scalar substep sensitivity propagation contains every constitutive state
   * advanced between local substeps. Derived models that advance additional state must return
   * false until that state is included in the propagated sensitivity.
   */
  virtual bool supportsGenericSubstepTangentPropagation() const { return true; }

  /** Lower bound used by the scalar one-population porosity solve. */
  virtual GenericReal<is_ad> scalarPorosityFloor() const { return _minimum_porosity; }

  /** Validate and, within tolerance, clamp the beginning-of-substep porosity to its floor. */
  GenericReal<is_ad> boundedBeginningPorosity() const;

  /** Configured lower bound used by the local porosity active set. */
  Real minimumPorosity() const { return _minimum_porosity; }

  /** Absolute tolerance used to activate/release the local porosity lower bound. */
  Real porosityBoundTolerance() const { return _porosity_bound_tolerance; }

  /** Return one finite, nonnegative Norton coefficient. */
  GenericReal<is_ad> creepCoefficient(std::size_t law_index) const;

  /** Evaluate C_i Lambda_i^n_i for one creep mechanism. */
  static GenericReal<is_ad> computeCreepRate(const CreepLaw & law,
                                             const GenericReal<is_ad> & coefficient,
                                             const GenericReal<is_ad> & gauge_stress);

  /**
   * Compute an initial guess for the value of the scalar. For some cases, an
   * intelligent starting point can provide enhanced robustness in the Newton
   * iterations. This is also an opportunity for classes that derive from this
   * to perform initialization tasks.
   * @param effective_trial_stress Effective trial stress
   */
  GenericReal<is_ad> initialGuess(const GenericReal<is_ad> & effective_trial_stress) override;

  GenericReal<is_ad> computeResidual(const GenericReal<is_ad> & effective_trial_stress,
                                     const GenericReal<is_ad> & scalar) override;
  GenericReal<is_ad> computeDerivative(const GenericReal<is_ad> & /*effective_trial_stress*/,
                                       const GenericReal<is_ad> & /*scalar*/) override
  {
    return _derivative;
  }

  void outputIterationSummary(std::stringstream * iter_output,
                              const unsigned int total_it) override;

  /**
   * LPS hydrostatic function H(M) = [1 + (1.5 M)^((n+1)/n) / n]^n and its first derivative. The
   * second derivative is evaluated only when requested.
   */
  template <typename T>
  static LpsH<T> computeH(Real n, const T & M, bool second_derivative = false);

  /**
   * Gauge residual F(Lambda) and dF/dLambda on the generalized LPS surface. T is Real for the
   * primal gauge-root solve and GenericReal<is_ad> for AD sensitivity reconstruction.
   */
  template <typename T>
  static T computeGaugeResidual(const T & equiv_stress,
                                const T & trial_gauge,
                                const HydrostaticStressState & hydrostatic_stress,
                                const T & porosity,
                                const CreepLaw & law,
                                T & derivative);

  /**
   * Larger of the deviatoric and hydrostatic asymptotic gauge-root estimates,
   * Lambda_q = q sqrt(A / (1 - (1 + alpha) f + alpha f^2)) and
   * Lambda_h = 1.5 max_k |p_eff,k| (f / n^n)^(1 / (n + 1)), used to start the gauge solve.
   */
  static Real asymptoticGaugeStress(Real q,
                                    const HydrostaticStressState & hydrostatic_stress,
                                    Real f,
                                    const CreepLaw & law);

  /// Positive raw stress scale used by the primal gauge solve.
  Real gaugeStressScaleRaw(Real equiv_stress,
                           const HydrostaticStressState & hydrostatic_stress) const;

  /// Recover AD sensitivity of a converged primal gauge root from F(Lambda,z)=0.
  GenericReal<is_ad>
  reconstructGaugeStressSensitivity(Real gauge_stress,
                                    const GenericReal<is_ad> & equiv_stress,
                                    const HydrostaticStressState & hydrostatic_stress,
                                    const GenericReal<is_ad> & porosity,
                                    const CreepLaw & law) const;

  /// Compute the gauge stress for a specific creep mechanism.
  GenericReal<is_ad> computeGaugeStress(const GenericReal<is_ad> & equiv_stress,
                                        const HydrostaticStressState & hydrostatic_stress,
                                        const GenericReal<is_ad> & porosity,
                                        const CreepLaw & law);

  /// Store one converged per-law gauge stress.
  void setGaugeStress(std::size_t law_index, const GenericReal<is_ad> & gauge_stress);

  /// Evaluate and store all gauge-stress diagnostics at one converged constitutive state.
  void setGaugeStresses(const GenericReal<is_ad> & equiv_stress,
                        const HydrostaticStressState & hydrostatic_stress,
                        const GenericReal<is_ad> & porosity);

  /// Z(M) and its (Lambda, p_eff) derivatives; second derivatives only when requested.
  static LpsPopulationTerms
  computeLpsPopulationTerms(const CreepLaw & law,
                            const GenericReal<is_ad> & gauge_stress,
                            const GenericReal<is_ad> & effective_hydro_stress,
                            bool second_derivatives);

  /// Analytical LPS partial derivatives; second derivatives only when requested.
  template <std::size_t M>
  static LpsDerivatives<M> computeLpsDerivatives(const GenericReal<is_ad> & gauge_stress,
                                                 const HydrostaticStressState & hydrostatic_stress,
                                                 const GenericReal<is_ad> & equiv_stress,
                                                 const PopulationState<M> & pore_porosity,
                                                 const CreepLaw & law,
                                                 bool second_derivatives = true);

  /**
   * Evaluate the summed LPS creep response without modifying material properties; local
   * derivatives with respect to (p, q, f_k) only when requested.
   */
  template <std::size_t M>
  LpsCreepResponse<M> evaluateLpsCreepResponse(const HydrostaticStressState & hydrostatic_stress,
                                               const GenericReal<is_ad> & equiv_stress,
                                               const GenericRankTwoTensor<is_ad> & dev_direction,
                                               const PopulationState<M> & pore_porosity,
                                               bool derivatives = true);

  /// Matrix hydrostatic stress for the spherical porous formulation.
  GenericReal<is_ad> matrixHydroStress(const GenericRankTwoTensor<is_ad> & stress) const;

  /// Apply the optional porosity pressure to an explicitly supplied matrix hydrostatic stress.
  GenericReal<is_ad> effectiveHydroStress(const GenericReal<is_ad> & matrix_hydro_stress) const;
  /// True when either deviatoric or hydrostatic stress can drive the porous viscoplastic response.
  bool hasViscoplasticDrive(const GenericReal<is_ad> & equiv_stress,
                            const HydrostaticStressState & hydrostatic_stress,
                            const GenericReal<is_ad> & porosity) const;
  /// Positive stress scale used to initialize and bound the gauge-stress Newton solve.
  GenericReal<is_ad> gaugeStressScale(const GenericReal<is_ad> & equiv_stress,
                                      const HydrostaticStressState & hydrostatic_stress) const;
  /// Perform one viscoplastic update over the current constitutive timestep.
  virtual void updateStateOneStep(GenericRankTwoTensor<is_ad> & elastic_strain_increment,
                                  GenericRankTwoTensor<is_ad> & inelastic_strain_increment,
                                  GenericRankTwoTensor<is_ad> & stress,
                                  const GenericRankFourTensor<is_ad> & elasticity_tensor,
                                  const GenericRankTwoTensor<is_ad> & elastic_strain_old,
                                  GenericReal<is_ad> & effective_inelastic_strain_increment);

  /**
   * Convert the physical effective creep increment to the controller increment after any active
   * porosity-floor projection. Unconstrained states use the effective increment unchanged.
   */
  Real
  substepControlIncrement(const GenericReal<is_ad> & effective_inelastic_strain_increment,
                          const GenericRankTwoTensor<is_ad> & raw_inelastic_strain_increment,
                          const GenericRankTwoTensor<is_ad> & admitted_inelastic_strain_increment,
                          bool constrained) const;

  /// Estimate the number of local constitutive substeps from the full-step trial stress.
  virtual unsigned int estimateNumberSubsteps(const GenericRankTwoTensor<is_ad> & stress);
  /// Estimate local substeps from an explicitly supplied hydrostatic driving stress and porosity.
  unsigned int estimateNumberSubstepsFromState(const GenericRankTwoTensor<is_ad> & stress,
                                               const HydrostaticStressState & hydrostatic_stress,
                                               const GenericReal<is_ad> & porosity);
  /// Convert a predicted full-step effective inelastic increment to a local substep count.
  unsigned int computeRequiredSubsteps(Real effective_inelastic_strain_increment) const;
  /// Estimate adaptive substeps from the previous accepted global-step substep-control rate.
  unsigned int estimateAdaptiveNumberSubstepsFromHistory() const;
  /// Store the converged current global-step physical effective inelastic rate.
  void recordEffectiveInelasticStrainRate(
      const GenericReal<is_ad> & effective_inelastic_strain_increment);
  /// Store the admitted global-step rate used by adaptive prediction and global timestep control.
  void recordSubstepControlInelasticStrainRate(Real substep_control_inelastic_strain_increment);
  /**
   * Check one accepted local admitted inelastic increment against the requested substep target. If
   * the target is exceeded, record an a-posteriori retry suggestion and throw so the adaptive
   * driver can restart from the accepted global-old state.
   */
  void checkSubstepIncrement(Real substep_control_inelastic_strain_increment,
                             unsigned int total_number_substeps,
                             unsigned int substep_index);

  /// Integrate a prescribed number of local constitutive substeps.
  void updateStateSubstepInternal(GenericRankTwoTensor<is_ad> & strain_increment,
                                  GenericRankTwoTensor<is_ad> & inelastic_strain_increment,
                                  GenericRankTwoTensor<is_ad> & stress_new,
                                  const GenericRankFourTensor<is_ad> & elasticity_tensor,
                                  const RankTwoTensor & elastic_strain_old,
                                  unsigned int total_number_substeps,
                                  bool enforce_substep_control = true,
                                  RankFourTensor * propagated_tangent = nullptr,
                                  bool * propagated_tangent_valid = nullptr);

private:
  /** Caller-owned and material state restored when one constitutive attempt is rejected. */
  struct ConstitutiveStateSnapshot
  {
    GenericRankTwoTensor<is_ad> strain_increment;
    GenericRankTwoTensor<is_ad> inelastic_strain_increment;
    GenericRankTwoTensor<is_ad> stress;
    GenericReal<is_ad> intermediate_porosity = 0.0;
    GenericReal<is_ad> hydro_stress = 0.0;
    GenericReal<is_ad> gauge_stress = 0.0;
    std::vector<GenericReal<is_ad>> gauge_stresses;
  };

  /** Partial derivatives needed to chain a smooth scalar local solve through later substeps. */
  struct ScalarSubstepSensitivity
  {
    bool valid = false;
    RankTwoTensor porosity_trial_strain;
    RankTwoTensor stress_porosity_begin;
    Real porosity_porosity_begin = 0.0;
  };

  ConstitutiveStateSnapshot
  captureConstitutiveState(const GenericRankTwoTensor<is_ad> & strain_increment,
                           const GenericRankTwoTensor<is_ad> & inelastic_strain_increment,
                           const GenericRankTwoTensor<is_ad> & stress) const;
  void restoreConstitutiveState(const ConstitutiveStateSnapshot & snapshot,
                                GenericRankTwoTensor<is_ad> & strain_increment,
                                GenericRankTwoTensor<is_ad> & inelastic_strain_increment,
                                GenericRankTwoTensor<is_ad> & stress);

  /**
   * Numerically differentiate the complete accepted multi-substep constitutive map.
   *
   * The one-step non-AD tangent is analytical. For more than one local substep, the accepted
   * algorithm also transports porosity and derived-model state between substeps. Replaying the
   * complete fixed-substep path captures those dependencies without dropping derived-state terms.
   * The helper restores the unperturbed accepted state before returning.
   */
  RankFourTensor
  computeSubsteppedConsistentTangent(const ConstitutiveStateSnapshot & snapshot,
                                     const GenericReal<is_ad> & beginning_porosity,
                                     const RankTwoTensor & accepted_stress,
                                     GenericRankTwoTensor<is_ad> & strain_increment,
                                     GenericRankTwoTensor<is_ad> & inelastic_strain_increment,
                                     GenericRankTwoTensor<is_ad> & stress_new,
                                     const GenericRankFourTensor<is_ad> & elasticity_tensor,
                                     const RankTwoTensor & elastic_strain_old,
                                     unsigned int total_number_substeps);

  /**
   * Chain smooth scalar one-step analytical sensitivities through a fixed accepted substep path.
   * Returns nullopt when the path contains state not covered by the generic propagation or reaches
   * a nonsmooth branch; the caller then uses the complete-path numerical tangent.
   */
  std::optional<RankFourTensor> computePropagatedSubsteppedConsistentTangent(
      const ConstitutiveStateSnapshot & snapshot,
      const GenericReal<is_ad> & beginning_porosity,
      GenericRankTwoTensor<is_ad> & strain_increment,
      GenericRankTwoTensor<is_ad> & inelastic_strain_increment,
      GenericRankTwoTensor<is_ad> & stress_new,
      const GenericRankFourTensor<is_ad> & elasticity_tensor,
      const RankTwoTensor & elastic_strain_old,
      unsigned int total_number_substeps);

  /// Local unknown indices; population k porosity is unknown POROSITY_INDEX + k.
  static constexpr unsigned int P_INDEX = 0;
  static constexpr unsigned int Q_INDEX = 1;
  static constexpr unsigned int POROSITY_INDEX = 2;

  template <std::size_t M>
  using LocalResidual = std::array<GenericReal<is_ad>, LOCAL_SYSTEM_SIZE<M>>;
  template <std::size_t M>
  using LocalJacobian =
      std::array<std::array<GenericReal<is_ad>, LOCAL_SYSTEM_SIZE<M>>, LOCAL_SYSTEM_SIZE<M>>;
  template <std::size_t M>
  using ScaledLocalJacobian =
      std::array<std::array<Real, LOCAL_SYSTEM_SIZE<M>>, LOCAL_SYSTEM_SIZE<M>>;

  /** Porosity-corrected isotropic elasticity and its derivative with respect to total porosity. */
  struct PorosityElasticityState
  {
    GenericRankFourTensor<is_ad> tensor;
    GenericRankFourTensor<is_ad> dporosity;
  };

  bool porosityDependentElasticityEnabled() const;
  PorosityElasticityState
  evaluatePorosityElasticity(const GenericRankFourTensor<is_ad> & dense_elasticity_tensor,
                             const GenericReal<is_ad> & porosity) const;

  template <std::size_t M>
  struct LocalCoordinates
  {
    GenericReal<is_ad> p = 0.0;
    GenericReal<is_ad> q = 0.0;
    PopulationState<M> pore_porosity{};
  };

  /** Trial data, numerical scales, and tolerances shared by one local constitutive solve. */
  template <std::size_t M>
  struct LocalSolveContext
  {
    const GenericReal<is_ad> & p_trial;
    const GenericRankTwoTensor<is_ad> & trial_dev_stress;
    const GenericReal<is_ad> & trial_equiv_stress;
    PopulationState<M> pore_porosity_begin{};
    /// Lower bound of each pore-population porosity, fixed for the local solve.
    PopulationState<M> porosity_floor{};
    const GenericRankTwoTensor<is_ad> & trial_elastic_strain_increment;
    const GenericRankTwoTensor<is_ad> & elastic_strain_old;
    const GenericRankFourTensor<is_ad> & elasticity_tensor;

    // Newton-variable and line-search scales are numerical-conditioning choices. Mechanical
    // convergence uses a physical driving-stress scale independent of max_inelastic_increment,
    // while porosity convergence has its own physical scale so merit balancing cannot loosen the
    // accepted Rf tolerance.
    Real p_scale = 1.0;
    Real q_scale = 1.0;
    Real mechanical_convergence_scale = 1.0;
    std::array<Real, M> porosity_variable_scale{};
    std::array<Real, M> porosity_merit_scale{};
    std::array<Real, M> porosity_convergence_scale{};
    /// Mechanical tolerances of the one-population reduced-porosity recovery.
    Real reduced_probe_tolerance = 0.0;
    Real reduced_final_tolerance = 0.0;
  };

  /** Fully evaluated local state: coordinates, active floors, residual, Jacobian, and response. */
  template <std::size_t M>
  struct LocalPoint
  {
    GenericReal<is_ad> p = 0.0;
    GenericReal<is_ad> q = 0.0;
    PopulationState<M> pore_porosity{};
    std::array<bool, M> floor_active{};
    LocalResidual<M> residual{};
    LocalJacobian<M> jacobian{};
    GenericRankTwoTensor<is_ad> inelastic_strain_increment;
    GenericReal<is_ad> effective_inelastic_strain_increment = 0.0;
    Real substep_control_inelastic_strain_increment = 0.0;
    /// Population porosity increments before the floor projection.
    PopulationState<M> raw_population_porosity_increment{};
    HydrostaticStressState hydrostatic_stress;

    LocalCoordinates<M> coordinates() const { return {p, q, pore_porosity}; }
  };

  /** Result of the one-population reduced-porosity recovery. */
  struct LocalSolveResult
  {
    LocalPoint<1> point;
    bool activate_floor = false;
    Real porosity_error_bound = std::numeric_limits<Real>::infinity();
  };

  struct ReducedPorosityBracket
  {
    explicit ReducedPorosityBracket(const LocalPoint<1> & lower_point) : lower(lower_point) {}

    bool complete() const { return upper.has_value(); }

    LocalPoint<1> lower;
    std::optional<LocalPoint<1>> upper;
  };

  struct ReducedPorosityTangent
  {
    GenericReal<is_ad> dp_df = 0.0;
    GenericReal<is_ad> dq_df = 0.0;
    GenericReal<is_ad> drhat_df = 0.0;
  };

  /**
   * Hook adapters for one local solve. The M = 1 solve uses the one-population hooks
   * (evaluateHydrostaticStress, scalarPorosityFloor, porosityStateAccepted); the M = N > 1 solve
   * uses the pore-population hooks.
   */
  template <std::size_t M>
  HydrostaticStressState localHydrostaticStress(const GenericReal<is_ad> & matrix_hydro_stress,
                                                const PopulationState<M> & pore_porosity) const;
  template <std::size_t M>
  void localPorosityStateAccepted(const GenericRankTwoTensor<is_ad> & inelastic_strain_increment,
                                  const PopulationState<M> & pore_porosity);

  template <std::size_t M>
  LocalPoint<M> evaluateLocalPoint(const LocalCoordinates<M> & coordinates,
                                   const LocalSolveContext<M> & context,
                                   const std::array<bool, M> & floor_active);
  template <std::size_t M>
  void initializeLocalSolveScales(LocalSolveContext<M> & context) const;
  /// Newton-variable (residual = false) or residual (residual = true) scales of the unknowns.
  template <std::size_t M>
  std::array<Real, LOCAL_SYSTEM_SIZE<M>> localScales(const LocalSolveContext<M> & context,
                                                     bool residual) const;
  template <std::size_t M>
  LocalResidual<M> scaledResidual(const LocalResidual<M> & residual,
                                  const LocalSolveContext<M> & context) const;
  template <std::size_t M>
  Real convergenceResidualNorm(const LocalResidual<M> & residual,
                               const LocalSolveContext<M> & context,
                               Real relative_tolerance) const;
  template <std::size_t M>
  ScaledLocalJacobian<M> scaledJacobian(const LocalJacobian<M> & jacobian,
                                        const LocalSolveContext<M> & context) const;
  template <std::size_t M>
  void validateFiniteLocalPoint(const LocalPoint<M> & point, const char * stage) const;
  template <std::size_t M>
  std::optional<LocalPoint<M>> backtrackingLineSearch(const LocalPoint<M> & point,
                                                      const LocalResidual<M> & correction_scaled,
                                                      Real initial_alpha,
                                                      const LocalSolveContext<M> & context);
  /// Equilibrate p and q with the pore porosities held fixed.
  template <std::size_t M>
  std::optional<LocalPoint<M>>
  solveMechanicalAtFixedPorosity(const LocalCoordinates<M> & seed,
                                 const std::array<bool, M> & floor_active,
                                 Real tolerance,
                                 const LocalSolveContext<M> & context);
  /**
   * Newton solve on the current floor active set. Returns with activate_floor set when a free
   * population reaches its lower bound and the active set must change.
   */
  template <std::size_t M>
  LocalPoint<M> solveCoupledNewton(LocalPoint<M> point,
                                   const LocalSolveContext<M> & context,
                                   std::array<bool, M> & activate_floor,
                                   bool & reduced_porosity_attempted);
  template <std::size_t M>
  LocalPoint<M> solvePorosityActiveSet(const LocalSolveContext<M> & context);
  template <std::size_t M>
  LocalPoint<M> reconstructImplicitSensitivity(const LocalPoint<M> & point,
                                               const LocalSolveContext<M> & context);
  /// Analytical tangent; the M = 1 solve can also return its substep-chaining sensitivity.
  template <std::size_t M>
  RankFourTensor
  computeConsistentTangent(const LocalPoint<M> & point,
                           const LocalSolveContext<M> & context,
                           ScalarSubstepSensitivity * substep_sensitivity = nullptr) const;
  template <std::size_t M>
  void commitLocalPoint(const LocalPoint<M> & point,
                        const LocalSolveContext<M> & context,
                        GenericRankTwoTensor<is_ad> & elastic_strain_increment,
                        GenericRankTwoTensor<is_ad> & inelastic_strain_increment,
                        GenericRankTwoTensor<is_ad> & stress,
                        GenericReal<is_ad> & effective_inelastic_strain_increment);
  /// One local constitutive update with M active pore populations.
  template <std::size_t M>
  void updateStateOneStepLocal(GenericRankTwoTensor<is_ad> & elastic_strain_increment,
                               GenericRankTwoTensor<is_ad> & inelastic_strain_increment,
                               GenericRankTwoTensor<is_ad> & stress,
                               const GenericRankFourTensor<is_ad> & elasticity_tensor,
                               const GenericRankTwoTensor<is_ad> & elastic_strain_old,
                               GenericReal<is_ad> & effective_inelastic_strain_increment);

  /// @{ Dense-limit J2 solve and reduced-porosity recovery of the one-population (M = 1) solve.
  bool denseLimitActive(const LocalSolveContext<1> & context) const;
  LocalPoint<1> evaluateDenseLimitPoint(const GenericReal<is_ad> & q,
                                        const LocalSolveContext<1> & context) const;
  LocalPoint<1> solveDenseLimit(const LocalSolveContext<1> & context) const;
  LocalPoint<1> verifyReducedConvergedPoint(const LocalSolveResult & reduced,
                                            const LocalSolveContext<1> & context);
  GenericReal<is_ad> impliedPorosity(const LocalPoint<1> & point) const;
  Real reducedPorosityResidual(const LocalPoint<1> & point) const;
  bool reducedPointConverged(const LocalPoint<1> & point,
                             const LocalSolveContext<1> & context) const;
  std::optional<LocalPoint<1>> solveReducedPoint(const LocalCoordinates<1> & seed,
                                                 const LocalSolveContext<1> & context,
                                                 Real & best_abs_rf_scaled);
  LocalCoordinates<1> reducedBracketMidpoint(const LocalPoint<1> & lower,
                                             const LocalPoint<1> & upper) const;
  std::optional<LocalPoint<1>>
  recoverReducedPorosityRootBeforeFold(ReducedPorosityBracket & bracket,
                                       const LocalPoint<1> & fold_upper,
                                       const LocalSolveContext<1> & context,
                                       Real & best_abs_rf_scaled);
  std::optional<LocalPoint<1>> discoverReducedPorosityBracket(ReducedPorosityBracket & bracket,
                                                              const LocalSolveContext<1> & context,
                                                              Real & best_abs_rf_scaled);
  std::optional<LocalSolveResult> solveReducedPorosityBracket(ReducedPorosityBracket & bracket,
                                                              const LocalSolveContext<1> & context,
                                                              Real & best_abs_rf_scaled);
  std::optional<ReducedPorosityTangent>
  computeReducedPorosityTangent(const LocalJacobian<1> & jacobian) const;
  std::optional<LocalSolveResult> solveReducedPorosityDownward(LocalPoint<1> upper,
                                                               const LocalSolveContext<1> & context,
                                                               Real & best_abs_rf_scaled);
  std::optional<LocalSolveResult> solveReducedPorosityUpward(const LocalPoint<1> & lower,
                                                             const LocalSolveContext<1> & context,
                                                             Real & best_abs_rf_scaled);
  std::optional<LocalSolveResult> solveReducedPorosity(const LocalPoint<1> & point,
                                                       const LocalSolveContext<1> & context,
                                                       bool & reduced_porosity_attempted);
  std::optional<LocalSolveResult> tryReducedPorosityRecovery(const LocalPoint<1> & point,
                                                             const LocalSolveContext<1> & context,
                                                             bool & reduced_porosity_attempted);
  /// @}
  bool adaptiveSubstepRefinementAvailable() const;

protected:
  /// Throw a recoverable exception naming the state, stage, and field when a value is nonfinite.
  template <typename T>
  void validateFiniteValue(const T & value,
                           const char * state_name,
                           const char * stage,
                           const char * field) const
  {
    const auto raw = MetaPhysicL::raw_value(value);
    if (!std::isfinite(raw))
      mooseException("In ",
                     this->_name,
                     ": nonfinite ",
                     state_name,
                     " during ",
                     stage,
                     " at qp ",
                     this->_qp,
                     ". ",
                     field,
                     " = ",
                     raw,
                     ".");
  }

  /// Apply validateFiniteValue to every component of a rank-two tensor.
  template <typename Tensor>
  void validateFiniteTensor(const Tensor & tensor,
                            const char * state_name,
                            const char * stage,
                            const char * field) const
  {
    for (auto i = 0u; i < 3; ++i)
      for (auto j = 0u; j < 3; ++j)
        validateFiniteValue(tensor(i, j), state_name, stage, field);
  }

  /// Equivalent von Mises stress of one deviatoric stress tensor.
  static GenericReal<is_ad> equivalentStress(const GenericRankTwoTensor<is_ad> & dev_stress);

  /// Independently evaluated creep mechanisms. Each LPS exponent owns its own gauge stress.
  std::vector<CreepLaw> _creep_laws;

  /// Optional gas pressure in the pore/bubble
  const GenericMaterialProperty<Real, is_ad> * const _additional_porosity_pressure;

  /// Gauge stress for the first active creep law, retained for backward-compatible output.
  GenericMaterialProperty<Real, is_ad> & _gauge_stress;

  /// Per-law gauge stress outputs, declared only when multiple creep laws are supplied.
  std::vector<GenericMaterialProperty<Real, is_ad> *> _gauge_stress_laws;

  /// Maximum ratio between the gauge stress and the equivalent stress/pressure scale
  const Real _maximum_gauge_ratio;
  /// Minimum stress scale below which viscoplasticity is not calculated
  const Real _minimum_stress_magnitude;

  /// Maximum value of equivalent stress above which an exception is thrown
  const Real _maximum_stress_magnitude;

  /// Whether and how local constitutive substepping is used
  const SubsteppingType _use_substepping;

  /// Target fraction of max_inelastic_increment in one local substep
  const Real _substep_tolerance;
  /// Whether a failed constitutive attempt is retried with more substeps
  const bool _adaptive_substepping;

  /// Maximum number of local constitutive substeps
  const unsigned int _maximum_number_substeps;
  /// Absolute symmetric-strain perturbation used by the non-AD multi-substep numerical tangent.
  const Real _substep_tangent_perturbation;
  /// Try smooth scalar state-sensitivity propagation before complete-path numerical replay.
  const bool _use_propagated_substep_tangent;

  /// Current converged global-step physical effective inelastic rate.
  GenericMaterialProperty<Real, is_ad> & _effective_inelastic_strain_rate;
  /// Previous accepted global-step physical effective inelastic rate.
  const MaterialProperty<Real> & _effective_inelastic_strain_rate_old;
  /// Current admitted inelastic rate used by adaptive prediction and global timestep control.
  GenericMaterialProperty<Real, is_ad> & _substep_control_inelastic_strain_rate;
  /// Previous accepted admitted inelastic rate used by adaptive substep prediction.
  const MaterialProperty<Real> & _substep_control_inelastic_strain_rate_old;

  /// A-posteriori number of substeps suggested by the last failed increment check.
  unsigned int _suggested_number_substeps;
  /// Admitted increment from the most recent one-step update, used only by the substep controller.
  Real _substep_control_inelastic_strain_increment;

  /// Container for matrix hydrostatic stress
  GenericReal<is_ad> _hydro_stress;
  /**
   * State used by SingleVariableReturnMappingSolution while solving for gauge stress. The generic
   * return-mapping callback only passes the equivalent stress and scalar unknown, so the explicitly
   * supplied hydrostatic stress, porosity, and active creep law are stored here for the duration of
   * the solve.
   */
  struct GaugeSolveState
  {
    HydrostaticStressState hydrostatic_stress;
    GenericReal<is_ad> porosity = 0.0;
    const CreepLaw * law = nullptr;

    // Primal roots from nearby gauge solves in the current constitutive attempt, indexed in
    // parallel with _creep_laws. Equal-power mechanisms share a root because the gauge surface is
    // independent of the creep coefficient. The cache is reset at every constitutive attempt.
    std::vector<Real> previous_gauge_stresses;
  };
  GaugeSolveState _gauge_solve_state;
  /// Rank two identity tensor
  const RankTwoTensor _identity_two;

  /// Container for dF/dLambda
  GenericReal<is_ad> _derivative;

private:
  bool _compute_consistent_tangent;
  bool _compute_substep_sensitivity;
  RankFourTensor _last_consistent_tangent;
  ScalarSubstepSensitivity _last_substep_sensitivity;

  /// Linear factor a_E in E(f) = E_dense (1 - a_E f), evaluated inside the local LPS solve.
  const Real _youngs_modulus_porosity_factor;
  /// Linear factor a_nu in nu(f) = nu_dense (1 - a_nu f), evaluated inside the local LPS solve.
  const Real _poissons_ratio_porosity_factor;

  const Real _minimum_porosity;
  const Real _porosity_bound_tolerance;
  const Real _local_newton_tolerance;
  const Real _local_newton_stagnation_tolerance;
  /// Absolute Rp-Rq residual tolerance; defaults to the low-drive cutoff for compatibility.
  const Real _local_newton_absolute_stress_tolerance;
  const unsigned int _local_newton_max_iterations;
  const Real _local_newton_relaxation;
  const unsigned int _local_newton_max_backtracks;
  const Real _local_porosity_scale_floor;
  const unsigned int _reduced_porosity_max_probes;
  const Real _reduced_porosity_probe_growth;
  const unsigned int _reduced_porosity_root_max_iterations;

protected:
  usingViscoplasticityStressUpdateBaseMembers;
};

template <bool is_ad, unsigned int N>
template <typename T>
typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::template LpsH<T>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::computeH(const Real n,
                                                           const T & M,
                                                           const bool second_derivative)
{
  constexpr auto beta = 1.5;

  auto result = LpsH<T>{};
  if (n == 1.0)
  {
    const auto beta_M = beta * M;
    result.value = 1.0 + Utility::pow<2>(beta_M);
    result.first = 2.0 * beta * beta * M;
    result.second = 2.0 * beta * beta;
    return result;
  }

  using std::pow;
  const auto exponent = (n + 1.0) / n;
  const auto mod = pow(beta * M, exponent);
  const auto y = 1.0 + mod / n;
  const auto y_n_minus_2 = pow(y, n - 2.0);
  const auto y_n_minus_1 = y_n_minus_2 * y;
  result.value = y_n_minus_1 * y;
  if (M == 0.0)
  {
    if (second_derivative && MooseUtils::absoluteFuzzyEqual(n, 1.0))
      result.second = 2.0 * beta * beta;
    return result;
  }

  const auto dmod_dM = exponent * mod / M;
  result.first = dmod_dM * y_n_minus_1;
  if (second_derivative)
  {
    const auto d2mod_dM2 = exponent * (exponent - 1.0) * mod / Utility::pow<2>(M);
    result.second =
        (n - 1.0) / n * Utility::pow<2>(dmod_dM) * y_n_minus_2 + d2mod_dM2 * y_n_minus_1;
  }
  return result;
}

template <bool is_ad, unsigned int N>
template <typename T>
T
PorousViscoplasticityStressUpdateTempl<is_ad, N>::computeGaugeResidual(
    const T & equiv_stress,
    const T & trial_gauge,
    const HydrostaticStressState & hydrostatic_stress,
    const T & porosity,
    const CreepLaw & law,
    T & derivative)
{
  using std::abs;

  // Population state is stored as GenericReal; the primal root solve evaluates it as Real.
  const auto scalar = [](const GenericReal<is_ad> & value) -> T
  {
    if constexpr (std::is_same_v<T, Real>)
      return MetaPhysicL::raw_value(value);
    else
      return value;
  };

  auto residual_left = Utility::pow<2>(equiv_stress / trial_gauge);
  auto dresidual_left_dtrial_gauge = -2.0 * residual_left / trial_gauge;
  const auto spherical_factor = 1.0 + porosity / 1.5;
  residual_left *= spherical_factor;
  dresidual_left_dtrial_gauge *= spherical_factor;

  /*
   * Generalized spherical LPS gauge surface for fixed pore-population fractions w_k:
   *
   *   F = A(f) (q / Lambda)^2 + f sum_k w_k Z(M_k) - 1 - alpha f^2,
   *
   * where M_k = |p_eff,k| / Lambda. This is deliberately not a pressure average. Equal
   * population pressures reduce exactly to the original one-population LPS surface.
   */
  T residual = residual_left - 1.0 - law.power_factor * Utility::pow<2>(porosity);
  derivative = dresidual_left_dtrial_gauge;

  const auto population_count = hydrostatic_stress.population_count;
  for (auto population_index = 0u; population_index < population_count; ++population_index)
  {
    const auto & population = hydrostatic_stress.populations[population_index];
    const auto weight = scalar(population.fraction);
    if (weight <= 0.0)
      continue;

    const auto M = abs(scalar(population.effective_hydro_stress)) / trial_gauge;
    const auto dM_dtrial_gauge = -M / trial_gauge;
    const auto h = computeH(law.power, M);
    const auto inverse_h = 1.0 / h.value;
    const auto Z = h.value + law.power_factor * inverse_h;
    const auto dZ_dM = h.first * (1.0 - law.power_factor * Utility::pow<2>(inverse_h));

    residual += porosity * weight * Z;
    derivative += porosity * weight * dZ_dM * dM_dtrial_gauge;
  }

  return residual;
}

using PorousViscoplasticityStressUpdate = PorousViscoplasticityStressUpdateTempl<false, 1>;
using ADPorousViscoplasticityStressUpdate = PorousViscoplasticityStressUpdateTempl<true, 1>;

template <bool is_ad, unsigned int N>
template <std::size_t M>
typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::template PopulationProjection<M>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::projectPopulationVolumetricIncrement(
    const PopulationState<M> & unconstrained_population_volumetric_increment,
    const PopulationState<M> & pore_porosity_begin,
    const PopulationState<M> & porosity_floor,
    const PopulationState<M> & dilution_coefficient,
    const std::array<bool, M> & floor_active)
{
  /*
   * An active floor fixes the population porosity increment, eps_a - d_a (S_A + S_F) = t_a, where
   * t_a = floor_a - f_a,begin and S_A, S_F sum the volumetric increments of the active and free
   * populations. Summing over the active set gives S_A = (T_A + D_A S_F) / (1 - D_A), with T_A and
   * D_A the summed active targets and dilution coefficients.
   */
  auto projection = PopulationProjection<M>{};
  projection.population_volumetric_increment = unconstrained_population_volumetric_increment;
  auto active_target = GenericReal<is_ad>(0.0);
  auto active_dilution = GenericReal<is_ad>(0.0);
  auto free_increment = GenericReal<is_ad>(0.0);
  for (const auto population_index : make_range(M))
  {
    if (floor_active[population_index])
    {
      active_target += porosity_floor[population_index] - pore_porosity_begin[population_index];
      active_dilution += dilution_coefficient[population_index];
    }
    else
      free_increment += unconstrained_population_volumetric_increment[population_index];
  }

  if (!anyFloorActive(floor_active))
    return projection;

  // Callers use d_i = f_old f_i,begin / f_begin, so D_A <= f_old < 1.
  projection.active_denominator = 1.0 - active_dilution;
  mooseAssert(projection.active_denominator > 0.0,
              "Singular pore-population lower-bound constraint.");

  const auto active_increment =
      (active_target + active_dilution * free_increment) / projection.active_denominator;
  for (const auto population_index : make_range(M))
    if (floor_active[population_index])
      projection.population_volumetric_increment[population_index] =
          porosity_floor[population_index] - pore_porosity_begin[population_index] +
          dilution_coefficient[population_index] * (active_increment + free_increment);

  return projection;
}

template <bool is_ad, unsigned int N>
template <std::size_t M>
typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::template LpsDerivatives<M>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::computeLpsDerivatives(
    const GenericReal<is_ad> & gauge_stress,
    const HydrostaticStressState & hydrostatic_stress,
    const GenericReal<is_ad> & equiv_stress,
    const PopulationState<M> & pore_porosity,
    const CreepLaw & law,
    const bool second_derivatives)
{
  mooseAssert(hydrostatic_stress.population_count == M,
              "The LPS derivatives require one hydrostatic population per pore population.");

  auto d = LpsDerivatives<M>{};
  const auto lambda = gauge_stress;
  const auto q = equiv_stress;
  const auto f = populationSum(pore_porosity);
  const auto alpha = law.power_factor;
  constexpr auto dA_df = 2.0 / 3.0;
  const auto A = 1.0 + 2.0 * f / 3.0;
  const auto q2_over_lambda2 = Utility::pow<2>(q / lambda);
  const auto left = A * q2_over_lambda2;

  d.F_lambda = -2.0 * left / lambda;
  d.F_q = 2.0 * A * q / Utility::pow<2>(lambda);
  if (second_derivatives)
  {
    d.F_lambdalambda = 6.0 * left / Utility::pow<2>(lambda);
    d.F_lambdaq = -4.0 * A * q / Utility::pow<3>(lambda);
  }

  for (const auto population_index : make_range(M))
  {
    const auto & population = hydrostatic_stress.populations[population_index];
    const auto fi = pore_porosity[population_index];
    const auto z = computeLpsPopulationTerms(
        law, lambda, population.effective_hydro_stress, second_derivatives);

    d.F_lambda += fi * z.Z_lambda;
    d.population_F_p[population_index] = fi * z.Z_p;
    d.F_p += d.population_F_p[population_index];
    for (const auto porosity_index : make_range(M))
    {
      const auto p_f = population.deffective_hydro_dporosity[porosity_index];
      const auto explicit_population = porosity_index == population_index ? Real(1.0) : Real(0.0);
      d.F_porosity[porosity_index] += explicit_population * z.Z + fi * z.Z_p * p_f;
    }

    if (!second_derivatives)
      continue;

    d.F_lambdalambda += fi * z.Z_lambdalambda;
    d.population_F_lambdap[population_index] = fi * z.Z_lambdap;
    d.F_lambdap += d.population_F_lambdap[population_index];
    d.population_F_pp[population_index] = fi * z.Z_pp;
    d.F_pp += d.population_F_pp[population_index];
    for (const auto porosity_index : make_range(M))
    {
      const auto p_f = population.deffective_hydro_dporosity[porosity_index];
      const auto explicit_population = porosity_index == population_index ? Real(1.0) : Real(0.0);
      d.F_lambdaporosity[porosity_index] +=
          explicit_population * z.Z_lambda + fi * z.Z_lambdap * p_f;
      d.population_F_pporosity[population_index][porosity_index] =
          explicit_population * z.Z_p + fi * z.Z_pp * p_f;
      d.F_pporosity[porosity_index] += d.population_F_pporosity[population_index][porosity_index];
    }
  }

  for (const auto porosity_index : make_range(M))
  {
    d.F_porosity[porosity_index] += dA_df * q2_over_lambda2 - 2.0 * alpha * f;
    if (second_derivatives)
      d.F_lambdaporosity[porosity_index] +=
          -2.0 * dA_df * Utility::pow<2>(q) / Utility::pow<3>(lambda);
  }

  return d;
}

template <bool is_ad, unsigned int N>
template <std::size_t M>
GenericReal<is_ad>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::populationSum(const PopulationState<M> & values)
{
  auto sum = GenericReal<is_ad>(0.0);
  for (const auto & value : values)
    sum += value;
  return sum;
}

template <bool is_ad, unsigned int N>
template <std::size_t M>
bool
PorousViscoplasticityStressUpdateTempl<is_ad, N>::anyFloorActive(
    const std::array<bool, M> & floor_active)
{
  for (const auto active : floor_active)
    if (active)
      return true;
  return false;
}
