//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "MooseTypes.h"
#include "MooseUtils.h"
#include "MaterialProperty.h"
#include "libmesh/utility.h"

#include <array>

/**
 * Stateless kernels of the spherical LPS porous gauge surface used by
 * PorousViscoplasticityStressUpdate: the hydrostatic function H(M), the gauge residual and its
 * partial derivatives, the Norton creep rate, and the pore-population porosity-floor projection.
 */
namespace PorousLPS
{
/** One Norton-type creep mechanism and its exponent-dependent porous gauge-surface factor. */
template <bool is_ad>
struct CreepLaw
{
  const GenericMaterialProperty<Real, is_ad> * coefficient = nullptr;
  Real power = 1.0;
  Real power_factor = 0.0;
};

/// One value per pore population.
template <bool is_ad, std::size_t M>
using PopulationState = std::array<GenericReal<is_ad>, M>;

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
template <bool is_ad>
struct LpsPopulationTerms
{
  GenericReal<is_ad> Z = 0.0;
  GenericReal<is_ad> Z_lambda = 0.0;
  GenericReal<is_ad> Z_p = 0.0;
  GenericReal<is_ad> Z_lambdalambda = 0.0;
  GenericReal<is_ad> Z_lambdap = 0.0;
  GenericReal<is_ad> Z_pp = 0.0;
};

/** First and second partial derivatives of the LPS gauge residual for M pore populations. */
template <bool is_ad, std::size_t M>
struct LpsDerivatives
{
  GenericReal<is_ad> F_lambda = 0.0;
  GenericReal<is_ad> F_p = 0.0;
  GenericReal<is_ad> F_q = 0.0;
  PopulationState<is_ad, M> F_porosity{};

  GenericReal<is_ad> F_lambdalambda = 0.0;
  GenericReal<is_ad> F_lambdap = 0.0;
  GenericReal<is_ad> F_lambdaq = 0.0;
  PopulationState<is_ad, M> F_lambdaporosity{};
  GenericReal<is_ad> F_pp = 0.0;
  PopulationState<is_ad, M> F_pporosity{};

  PopulationState<is_ad, M> population_F_p{};
  PopulationState<is_ad, M> population_F_lambdap{};
  PopulationState<is_ad, M> population_F_pp{};
  std::array<PopulationState<is_ad, M>, M> population_F_pporosity{};
};

/** Value-only result of applying pore-population lower bounds. */
template <typename T, std::size_t M>
struct PopulationProjection
{
  std::array<T, M> population_volumetric_increment{};
  /// 1 - D_A, where D_A is the summed dilution coefficient of the active populations.
  T active_denominator = 1.0;
};

/** One pore population's share of total porosity and hydrostatic driving stress. */
template <bool is_ad, unsigned int N>
struct HydrostaticStressPopulation
{
  /// Share f_i / f of total porosity; 1 in a one-population state.
  GenericReal<is_ad> fraction = 1.0;
  GenericReal<is_ad> effective_hydro_stress = 0.0;
  /**
   * Derivatives with respect to the porosity unknowns of the local solve: the pore-population
   * porosities, or total porosity (entry 0) in a one-population solve.
   */
  PopulationState<is_ad, N> deffective_hydro_dporosity{};
};

/** Hydrostatic driving state for the pore populations of one local solve. */
template <bool is_ad, unsigned int N>
struct HydrostaticStressState
{
  std::array<HydrostaticStressPopulation<is_ad, N>, N> populations{};
  unsigned int population_count = 1;

  /** One-population state with pressure p_eff and derivative dp_eff/df. */
  static HydrostaticStressState onePopulation(const GenericReal<is_ad> & effective_hydro_stress,
                                              const GenericReal<is_ad> & deffective_hydro_df);
};

/// Sum over pore populations, e.g. total porosity from the population porosities.
template <std::size_t M, typename T>
T populationSum(const std::array<T, M> & values);

/// Whether any pore-population lower bound is active.
template <std::size_t M>
bool anyFloorActive(const std::array<bool, M> & floor_active);

/** Apply the active pore-population porosity floors to the volumetric LPS increments. */
template <std::size_t M, typename T>
PopulationProjection<T, M>
projectPopulationVolumetricIncrement(const std::array<T, M> & unconstrained_volumetric_increment,
                                     const std::array<T, M> & pore_porosity_begin,
                                     const std::array<T, M> & porosity_floor,
                                     const std::array<T, M> & dilution_coefficient,
                                     const std::array<bool, M> & floor_active);

/** Evaluate C_i Lambda_i^n_i for one creep mechanism. */
template <bool is_ad>
GenericReal<is_ad> computeCreepRate(const CreepLaw<is_ad> & law,
                                    const GenericReal<is_ad> & coefficient,
                                    const GenericReal<is_ad> & gauge_stress);

/**
 * LPS hydrostatic function H(M) = [1 + (1.5 M)^((n+1)/n) / n]^n and its first derivative. The
 * second derivative is evaluated only when requested.
 */
template <typename T>
LpsH<T> computeH(Real n, const T & M, bool second_derivative = false);

/**
 * Gauge residual F(Lambda) and dF/dLambda on the generalized LPS surface. T is Real for the
 * primal gauge-root solve and GenericReal<is_ad> for AD sensitivity reconstruction.
 */
template <typename T, bool is_ad, unsigned int N>
T computeGaugeResidual(const T & equiv_stress,
                       const T & trial_gauge,
                       const HydrostaticStressState<is_ad, N> & hydrostatic_stress,
                       const T & porosity,
                       const CreepLaw<is_ad> & law,
                       T & derivative);

/**
 * Larger of the deviatoric and hydrostatic asymptotic gauge-root estimates,
 * Lambda_q = q sqrt(A / (1 - (1 + alpha) f + alpha f^2)) and
 * Lambda_h = 1.5 max_k |p_eff,k| (f / n^n)^(1 / (n + 1)), used to start the gauge solve.
 */
template <bool is_ad, unsigned int N>
Real asymptoticGaugeStress(Real q,
                           const HydrostaticStressState<is_ad, N> & hydrostatic_stress,
                           Real f,
                           const CreepLaw<is_ad> & law);

/// Largest |p_eff| over the pore populations with a positive porosity fraction.
template <bool is_ad, unsigned int N>
Real maximumEffectiveHydroStress(const HydrostaticStressState<is_ad, N> & hydrostatic_stress);

/// Z(M) and its (Lambda, p_eff) derivatives; second derivatives only when requested.
template <bool is_ad>
LpsPopulationTerms<is_ad>
computeLpsPopulationTerms(const CreepLaw<is_ad> & law,
                          const GenericReal<is_ad> & gauge_stress,
                          const GenericReal<is_ad> & effective_hydro_stress,
                          bool second_derivatives);

/// Analytical LPS partial derivatives; second derivatives only when requested.
template <std::size_t M, bool is_ad, unsigned int N>
LpsDerivatives<is_ad, M>
computeLpsDerivatives(const GenericReal<is_ad> & gauge_stress,
                      const HydrostaticStressState<is_ad, N> & hydrostatic_stress,
                      const GenericReal<is_ad> & equiv_stress,
                      const PopulationState<is_ad, M> & pore_porosity,
                      const CreepLaw<is_ad> & law,
                      bool second_derivatives = true);
}

namespace PorousLPS
{
template <bool is_ad, unsigned int N>
HydrostaticStressState<is_ad, N>
HydrostaticStressState<is_ad, N>::onePopulation(const GenericReal<is_ad> & effective_hydro_stress,
                                                const GenericReal<is_ad> & deffective_hydro_df)
{
  auto state = HydrostaticStressState{};
  state.populations[0].effective_hydro_stress = effective_hydro_stress;
  state.populations[0].deffective_hydro_dporosity[0] = deffective_hydro_df;
  return state;
}

template <std::size_t M, typename T>
T
populationSum(const std::array<T, M> & values)
{
  auto sum = T(0.0);
  for (const auto & value : values)
    sum += value;
  return sum;
}

template <std::size_t M>
bool
anyFloorActive(const std::array<bool, M> & floor_active)
{
  for (const auto active : floor_active)
    if (active)
      return true;
  return false;
}

template <std::size_t M, typename T>
PopulationProjection<T, M>
projectPopulationVolumetricIncrement(const std::array<T, M> & unconstrained_volumetric_increment,
                                     const std::array<T, M> & pore_porosity_begin,
                                     const std::array<T, M> & porosity_floor,
                                     const std::array<T, M> & dilution_coefficient,
                                     const std::array<bool, M> & floor_active)
{
  /*
   * An active floor fixes the population porosity increment, eps_a - d_a (S_A + S_F) = t_a, where
   * t_a = floor_a - f_a,begin and S_A, S_F sum the volumetric increments of the active and free
   * populations. Summing over the active set gives S_A = (T_A + D_A S_F) / (1 - D_A), with T_A and
   * D_A the summed active targets and dilution coefficients.
   */
  auto projection = PopulationProjection<T, M>{};
  projection.population_volumetric_increment = unconstrained_volumetric_increment;
  auto active_target = T(0.0);
  auto active_dilution = T(0.0);
  auto free_increment = T(0.0);
  for (const auto population_index : make_range(M))
  {
    if (floor_active[population_index])
    {
      active_target += porosity_floor[population_index] - pore_porosity_begin[population_index];
      active_dilution += dilution_coefficient[population_index];
    }
    else
      free_increment += unconstrained_volumetric_increment[population_index];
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

template <bool is_ad>
GenericReal<is_ad>
computeCreepRate(const CreepLaw<is_ad> & law,
                 const GenericReal<is_ad> & coefficient,
                 const GenericReal<is_ad> & gauge_stress)
{
  if (law.power == 1.0)
    return coefficient * gauge_stress;
  if (law.power == 3.0)
    return coefficient * gauge_stress * gauge_stress * gauge_stress;

  using std::pow;
  return coefficient * pow(gauge_stress, law.power);
}

template <typename T>
LpsH<T>
computeH(const Real n, const T & M, const bool second_derivative)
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

template <typename T, bool is_ad, unsigned int N>
T
computeGaugeResidual(const T & equiv_stress,
                     const T & trial_gauge,
                     const HydrostaticStressState<is_ad, N> & hydrostatic_stress,
                     const T & porosity,
                     const CreepLaw<is_ad> & law,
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

template <bool is_ad, unsigned int N>
Real
asymptoticGaugeStress(const Real q,
                      const HydrostaticStressState<is_ad, N> & hydrostatic_stress,
                      const Real f,
                      const CreepLaw<is_ad> & law)
{
  using std::pow;
  using std::sqrt;

  const auto alpha = law.power_factor;
  const auto A = 1.0 + 2.0 * f / 3.0;
  const auto denominator = 1.0 - (1.0 + alpha) * f + alpha * Utility::pow<2>(f);

  auto lambda_q = 0.0;
  if (denominator > 0.0)
    lambda_q = q * sqrt(A / denominator);

  const auto maximum_hydro = maximumEffectiveHydroStress(hydrostatic_stress);

  auto lambda_h = 0.0;
  if (maximum_hydro > 0.0)
  {
    if (law.power == 3.0)
      // n = 3 gives n^n = 27 and 1 / (n + 1) = 1 / 4; avoid two general pow() calls
      // in the hot root-solve initialization path.
      lambda_h = 1.5 * maximum_hydro * sqrt(sqrt(f / 27.0));
    else
    {
      const auto n_to_n = pow(law.power, law.power);
      lambda_h = 1.5 * maximum_hydro * pow(f / n_to_n, 1.0 / (law.power + 1.0));
    }
  }

  return std::max(lambda_q, lambda_h);
}

template <bool is_ad, unsigned int N>
Real
maximumEffectiveHydroStress(const HydrostaticStressState<is_ad, N> & hydrostatic_stress)
{
  auto maximum = Real(0.0);
  for (const auto population_index : make_range(hydrostatic_stress.population_count))
  {
    const auto & population = hydrostatic_stress.populations[population_index];
    if (MetaPhysicL::raw_value(population.fraction) > 0.0)
      maximum =
          std::max(maximum, std::abs(MetaPhysicL::raw_value(population.effective_hydro_stress)));
  }
  return maximum;
}

template <bool is_ad>
LpsPopulationTerms<is_ad>
computeLpsPopulationTerms(const CreepLaw<is_ad> & law,
                          const GenericReal<is_ad> & gauge_stress,
                          const GenericReal<is_ad> & effective_hydro_stress,
                          const bool second_derivatives)
{
  using std::abs;

  auto t = LpsPopulationTerms<is_ad>{};
  const auto & lambda = gauge_stress;
  const auto & p_eff = effective_hydro_stress;

  if (law.power == 1.0)
  {
    // For the linear law Z = 1 + (3 p_eff / 2 Lambda)^2. Differentiate this expression
    // directly in signed pressure so the exact finite curvature is retained at p_eff = 0.
    constexpr auto beta_squared = 2.25;
    const auto pressure_ratio_squared = Utility::pow<2>(p_eff / lambda);
    t.Z = 1.0 + beta_squared * pressure_ratio_squared;
    t.Z_lambda = -2.0 * beta_squared * pressure_ratio_squared / lambda;
    t.Z_p = 2.0 * beta_squared * p_eff / Utility::pow<2>(lambda);
    if (second_derivatives)
    {
      t.Z_lambdalambda = 6.0 * beta_squared * pressure_ratio_squared / Utility::pow<2>(lambda);
      t.Z_lambdap = -4.0 * beta_squared * p_eff / Utility::pow<3>(lambda);
      t.Z_pp = 2.0 * beta_squared / Utility::pow<2>(lambda);
    }
    return t;
  }

  const auto alpha = law.power_factor;
  const auto M = abs(p_eff) / lambda;
  const auto sign_p = p_eff > 0.0 ? Real(1.0) : (p_eff < 0.0 ? Real(-1.0) : Real(0.0));

  const auto h = computeH(law.power, M, second_derivatives);
  t.Z = h.value + alpha / h.value;
  const auto dZ_dM = h.first * (1.0 - alpha / Utility::pow<2>(h.value));

  const auto M_lambda = -M / lambda;
  const auto M_p = sign_p / lambda;
  t.Z_lambda = dZ_dM * M_lambda;
  t.Z_p = dZ_dM * M_p;

  if (second_derivatives)
  {
    const auto d2Z_dM2 = h.second * (1.0 - alpha / Utility::pow<2>(h.value)) +
                         2.0 * alpha * Utility::pow<2>(h.first) / Utility::pow<3>(h.value);
    const auto M_lambdalambda = 2.0 * M / Utility::pow<2>(lambda);
    const auto M_lambdap = -sign_p / Utility::pow<2>(lambda);
    t.Z_lambdalambda = d2Z_dM2 * Utility::pow<2>(M_lambda) + dZ_dM * M_lambdalambda;
    t.Z_lambdap = d2Z_dM2 * M_lambda * M_p + dZ_dM * M_lambdap;
    t.Z_pp = d2Z_dM2 * Utility::pow<2>(M_p);
  }
  return t;
}

template <std::size_t M, bool is_ad, unsigned int N>
LpsDerivatives<is_ad, M>
computeLpsDerivatives(const GenericReal<is_ad> & gauge_stress,
                      const HydrostaticStressState<is_ad, N> & hydrostatic_stress,
                      const GenericReal<is_ad> & equiv_stress,
                      const PopulationState<is_ad, M> & pore_porosity,
                      const CreepLaw<is_ad> & law,
                      const bool second_derivatives)
{
  mooseAssert(hydrostatic_stress.population_count == M,
              "The LPS derivatives require one hydrostatic population per pore population.");

  auto d = LpsDerivatives<is_ad, M>{};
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
}
