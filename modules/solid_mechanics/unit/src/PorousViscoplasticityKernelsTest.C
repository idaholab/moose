//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "gtest/gtest.h"

#include "PorousViscoplasticityStressUpdate.h"

#include "libmesh/utility.h"

namespace
{
/// Exposes the static porous-LPS kernels to the tests; never constructed.
struct Kernels : public PorousViscoplasticityStressUpdateTempl<false, 2>
{
  using Base = PorousViscoplasticityStressUpdateTempl<false, 2>;
  using Base::asymptoticGaugeStress;
  using Base::computeCreepRate;
  using Base::computeGaugeResidual;
  using Base::computeH;
  using Base::computeLpsDerivatives;
  using Base::CreepLaw;
  using Base::HydrostaticStressState;
  using Base::PorePorosityState;
  using Base::projectPopulationVolumetricIncrement;
};

using CreepLaw = Kernels::CreepLaw;
using HydrostaticStressState = Kernels::HydrostaticStressState;
using PorePorosityState = Kernels::PorePorosityState;

/// beta^2 for the LPS hydrostatic factor beta = 3/2.
constexpr Real beta_squared = 2.25;

/**
 * Agreement to |actual - expected| <= abs + rel max(|actual|, |expected|). The default limits
 * accept roundoff between algebraically identical expressions.
 */
::testing::AssertionResult
close(const Real actual, const Real expected, const Real rel = 5.0e-13, const Real abs = 5.0e-30)
{
  const auto tolerance = abs + rel * std::max(std::abs(actual), std::abs(expected));
  if (std::isfinite(actual) && std::isfinite(expected) && std::abs(actual - expected) <= tolerance)
    return ::testing::AssertionSuccess();
  return ::testing::AssertionFailure()
         << "actual = " << actual << ", expected = " << expected << ", tolerance = " << tolerance;
}

CreepLaw
law(const Real power)
{
  return CreepLaw{nullptr, power, (power - 1.0) / (power + 1.0)};
}

/// Two-population state with fractions 0.4 and 0.6 and a fixed population-1 pressure.
HydrostaticStressState
twoPopulationState(const Real pressure_0,
                   const PorePorosityState & dpressure_0_dporosity,
                   const PorePorosityState & dpressure_1_dporosity = {0.0, 0.0})
{
  auto state = HydrostaticStressState{};
  state.population_count = 2;
  state.populations[0].fraction = 0.4;
  state.populations[0].effective_hydro_stress = pressure_0;
  state.populations[0].deffective_hydro_dporosity = dpressure_0_dporosity;
  state.populations[1].fraction = 0.6;
  state.populations[1].effective_hydro_stress = -8.0e7;
  state.populations[1].deffective_hydro_dporosity = dpressure_1_dporosity;
  return state;
}
}

TEST(PorousViscoplasticityKernels, LinearLawDerivatives)
{
  constexpr auto dA_df = 2.0 / 3.0;
  constexpr auto gauge_stress = 2.3e8;
  constexpr auto equiv_stress = 1.7e8;
  constexpr auto porosity = 0.18;

  // (signed effective pressure, dp_eff/df) pairs.
  for (const auto & sample :
       std::array<std::pair<Real, Real>, 3>{{{0.0, 6.0e7}, {6.2e7, 0.0}, {-6.2e7, 0.0}}})
  {
    const auto pressure = sample.first;
    const auto deffective_hydro_df = sample.second;
    SCOPED_TRACE("p = " + std::to_string(pressure));
    const auto d = Kernels::computeLpsDerivatives<1>(
        gauge_stress,
        HydrostaticStressState::onePopulation(pressure, deffective_hydro_df),
        equiv_stress,
        {porosity},
        law(1.0));

    // For n = 1, F = A(f) (q / Lambda)^2 + f Z - 1 with Z = 1 + beta^2 (p / Lambda)^2.
    const auto A = 1.0 + 2.0 * porosity / 3.0;
    const auto q2_over_lambda2 = Utility::pow<2>(equiv_stress / gauge_stress);
    const auto left = A * q2_over_lambda2;
    const auto pressure_ratio_squared = Utility::pow<2>(pressure / gauge_stress);
    const auto Z = 1.0 + beta_squared * pressure_ratio_squared;
    const auto Z_lambda = -2.0 * beta_squared * pressure_ratio_squared / gauge_stress;
    const auto Z_p = 2.0 * beta_squared * pressure / Utility::pow<2>(gauge_stress);
    const auto Z_lambdalambda =
        6.0 * beta_squared * pressure_ratio_squared / Utility::pow<2>(gauge_stress);
    const auto Z_lambdap = -4.0 * beta_squared * pressure / Utility::pow<3>(gauge_stress);
    const auto Z_pp = 2.0 * beta_squared / Utility::pow<2>(gauge_stress);

    EXPECT_TRUE(close(d.F_lambda, -2.0 * left / gauge_stress + porosity * Z_lambda));
    EXPECT_TRUE(close(d.F_p, porosity * Z_p));
    EXPECT_TRUE(close(d.F_q, 2.0 * A * equiv_stress / Utility::pow<2>(gauge_stress)));
    EXPECT_TRUE(
        close(d.F_porosity[0], dA_df * q2_over_lambda2 + Z + porosity * Z_p * deffective_hydro_df));
    EXPECT_TRUE(close(d.F_lambdalambda,
                      6.0 * left / Utility::pow<2>(gauge_stress) + porosity * Z_lambdalambda));
    EXPECT_TRUE(close(d.F_lambdap, porosity * Z_lambdap));
    EXPECT_TRUE(close(d.F_lambdaq, -4.0 * A * equiv_stress / Utility::pow<3>(gauge_stress)));
    EXPECT_TRUE(close(d.F_lambdaporosity[0],
                      -2.0 * dA_df * Utility::pow<2>(equiv_stress) / Utility::pow<3>(gauge_stress) +
                          Z_lambda + porosity * Z_lambdap * deffective_hydro_df));
    EXPECT_TRUE(close(d.F_pp, porosity * Z_pp));
    EXPECT_TRUE(close(d.F_pporosity[0], Z_p + porosity * Z_pp * deffective_hydro_df));

    if (pressure != 0.0)
      continue;

    // At exactly zero signed pressure the n = 1 first pressure derivative vanishes, but the finite
    // pressure curvature and the p-f mixed derivative through the pressure closure must survive.
    EXPECT_TRUE(close(d.F_p, 0.0));
    EXPECT_TRUE(close(d.F_lambdap, 0.0));
    EXPECT_TRUE(close(d.F_pp, porosity * 2.0 * beta_squared / Utility::pow<2>(gauge_stress)));
    EXPECT_TRUE(
        close(d.F_pporosity[0],
              porosity * 2.0 * beta_squared * deffective_hydro_df / Utility::pow<2>(gauge_stress)));

    // Independent central finite differences provide a numerical oracle for the two derivatives
    // most easily lost by an |p|-based exact-zero branch.
    constexpr auto pressure_step = 2.0e4;
    constexpr auto porosity_step = 1.0e-5;
    const auto residual =
        [deffective_hydro_df](const Real matrix_pressure, const Real local_porosity)
    {
      const auto effective_pressure =
          matrix_pressure + deffective_hydro_df * (local_porosity - porosity);
      return (1.0 + 2.0 * local_porosity / 3.0) * Utility::pow<2>(equiv_stress / gauge_stress) +
             local_porosity *
                 (1.0 + beta_squared * Utility::pow<2>(effective_pressure / gauge_stress)) -
             1.0;
    };
    const auto Fpp_fd = (residual(pressure_step, porosity) - 2.0 * residual(0.0, porosity) +
                         residual(-pressure_step, porosity)) /
                        Utility::pow<2>(pressure_step);
    const auto Fpf_fd = (residual(pressure_step, porosity + porosity_step) -
                         residual(pressure_step, porosity - porosity_step) -
                         residual(-pressure_step, porosity + porosity_step) +
                         residual(-pressure_step, porosity - porosity_step)) /
                        (4.0 * pressure_step * porosity_step);
    // The limits cover the truncation and cancellation error of these finite-difference steps.
    EXPECT_TRUE(close(d.F_pp, Fpp_fd, 2.0e-7, 1.0e-25));
    EXPECT_TRUE(close(d.F_pporosity[0], Fpf_fd, 2.0e-7, 1.0e-18));
  }
}

TEST(PorousViscoplasticityKernels, HigherPowerNearZeroPressure)
{
  constexpr auto beta = 1.5;
  constexpr auto gauge_stress = 2.3e8;
  constexpr auto equiv_stress = 1.7e8;
  constexpr auto porosity = 0.18;
  constexpr auto deffective_hydro_df = 6.0e7;
  // The leading-order asymptotic expansions below hold to this relative accuracy for M <= 1e-6.
  constexpr auto asymptotic_tolerance = 1.0e-5;

  for (const auto power : {3.0, 4.5})
  {
    SCOPED_TRACE("n = " + std::to_string(power));
    const auto alpha = (power - 1.0) / (power + 1.0);
    const auto exponent = (power + 1.0) / power;
    const auto lps_law = law(power);
    const auto derivatives_at =
        [&lps_law, &gauge_stress, &equiv_stress, &deffective_hydro_df](const Real pressure)
    {
      return Kernels::computeLpsDerivatives<1>(
          gauge_stress,
          HydrostaticStressState::onePopulation(pressure, deffective_hydro_df),
          equiv_stress,
          {porosity},
          lps_law);
    };

    const auto zero = derivatives_at(0.0);
    const auto h_zero = Kernels::computeH(power, Real(0.0), true);
    EXPECT_TRUE(close(h_zero.value, 1.0));
    EXPECT_TRUE(close(h_zero.first, 0.0));
    EXPECT_TRUE(close(h_zero.second, 0.0));
    EXPECT_TRUE(close(zero.F_p, 0.0));
    EXPECT_TRUE(close(zero.F_pp, 0.0));
    EXPECT_TRUE(close(zero.F_pporosity[0], 0.0));

    // For n > 1 and M -> 0+, Z = H + alpha/H has
    //   Z_M  ~ (2/n) beta^(1+1/n) M^(1/n),
    //   Z_MM ~ (2/n^2) beta^(1+1/n) M^(1/n-1).
    // Thus the signed first pressure derivative vanishes continuously and changes sign, while
    // the pressure curvature is positive, even in pressure, and diverges toward zero pressure.
    const auto beta_to_exponent = std::pow(beta, exponent);
    const auto Z_M = [power, beta_to_exponent](const Real M)
    { return 2.0 / power * beta_to_exponent * std::pow(M, 1.0 / power); };
    const auto Z_MM = [power, beta_to_exponent](const Real M)
    { return 2.0 / Utility::pow<2>(power) * beta_to_exponent * std::pow(M, 1.0 / power - 1.0); };

    for (const auto M : {1.0e-6, 1.0e-8})
    {
      const auto plus = derivatives_at(gauge_stress * M);
      const auto minus = derivatives_at(-gauge_stress * M);
      const auto F_p = porosity * Z_M(M) / gauge_stress;
      const auto F_pp = porosity * Z_MM(M) / Utility::pow<2>(gauge_stress);
      const auto F_pf_even = deffective_hydro_df * F_pp;
      const auto F_pf_odd = Z_M(M) / gauge_stress;

      EXPECT_TRUE(close(plus.F_p, F_p, asymptotic_tolerance));
      EXPECT_TRUE(close(minus.F_p, -F_p, asymptotic_tolerance));
      EXPECT_TRUE(close(plus.F_pp, F_pp, asymptotic_tolerance));
      EXPECT_TRUE(close(minus.F_pp, F_pp, asymptotic_tolerance));
      EXPECT_TRUE(close(plus.F_pporosity[0], F_pf_even + F_pf_odd, asymptotic_tolerance));
      EXPECT_TRUE(close(minus.F_pporosity[0], F_pf_even - F_pf_odd, asymptotic_tolerance));
    }

    // A centered pressure crossing does not approach a finite second derivative. Its secant
    // curvature grows as h^(-(n-1)/n), which distinguishes this C1/non-C2 point from the
    // finite-curvature n = 1 case.
    const auto residual = [power, alpha, exponent, porosity](const Real pressure)
    {
      const auto M = std::abs(pressure) / gauge_stress;
      const auto H = std::pow(1.0 + std::pow(beta * M, exponent) / power, power);
      return (1.0 + 2.0 * porosity / 3.0) * Utility::pow<2>(equiv_stress / gauge_stress) +
             porosity * (H + alpha / H) - 1.0 - alpha * Utility::pow<2>(porosity);
    };
    const auto crossing_curvature = [&residual](const Real M)
    {
      const auto pressure = gauge_stress * M;
      return (residual(pressure) - 2.0 * residual(0.0) + residual(-pressure)) /
             Utility::pow<2>(pressure);
    };
    constexpr auto M_large = 1.0e-5;
    constexpr auto M_small = 1.0e-7;
    const auto curvature_large = crossing_curvature(M_large);
    const auto curvature_small = crossing_curvature(M_small);
    EXPECT_GT(curvature_large, 0.0);
    EXPECT_GT(curvature_small, curvature_large);
    // The secant ratio follows the power law to the accuracy of the leading-order expansion.
    EXPECT_TRUE(close(curvature_small / curvature_large,
                      std::pow(M_small / M_large, -(power - 1.0) / power),
                      1.0e-4,
                      1.0e-12));

    // Repeat the signed/zero contract population-by-population for the two-population kernel.
    const auto pore_porosity = PorePorosityState{0.08, 0.13};
    const auto population_at =
        [&lps_law, &pore_porosity, &gauge_stress, &equiv_stress](const Real pressure)
    {
      return Kernels::computeLpsDerivatives<2>(
          gauge_stress,
          twoPopulationState(pressure, {deffective_hydro_df, 0.0}),
          equiv_stress,
          pore_porosity,
          lps_law);
    };
    const auto population_zero = population_at(0.0);
    EXPECT_TRUE(close(population_zero.population_F_p[0], 0.0));
    EXPECT_TRUE(close(population_zero.population_F_pp[0], 0.0));
    EXPECT_TRUE(close(population_zero.population_F_pporosity[0][0], 0.0));

    constexpr auto M = 1.0e-7;
    const auto plus = population_at(gauge_stress * M);
    const auto minus = population_at(-gauge_stress * M);
    const auto F_p = pore_porosity[0] * Z_M(M) / gauge_stress;
    const auto F_pp = pore_porosity[0] * Z_MM(M) / Utility::pow<2>(gauge_stress);
    const auto mixed_even = deffective_hydro_df * F_pp;
    const auto mixed_odd = Z_M(M) / gauge_stress;
    EXPECT_TRUE(close(plus.population_F_p[0], F_p, asymptotic_tolerance));
    EXPECT_TRUE(close(minus.population_F_p[0], -F_p, asymptotic_tolerance));
    EXPECT_TRUE(close(plus.population_F_pp[0], F_pp, asymptotic_tolerance));
    EXPECT_TRUE(close(minus.population_F_pp[0], F_pp, asymptotic_tolerance));
    EXPECT_TRUE(
        close(plus.population_F_pporosity[0][0], mixed_even + mixed_odd, asymptotic_tolerance));
    EXPECT_TRUE(
        close(minus.population_F_pporosity[0][0], mixed_even - mixed_odd, asymptotic_tolerance));
  }
}

TEST(PorousViscoplasticityKernels, HAndCreepRate)
{
  const auto n1_zero = Kernels::computeH(1.0, Real(0.0), true);
  EXPECT_TRUE(close(n1_zero.value, 1.0));
  EXPECT_TRUE(close(n1_zero.first, 0.0));
  EXPECT_TRUE(close(n1_zero.second, 2.0 * beta_squared));

  // The n = 1 and n = 3 creep rates use specialized products instead of pow.
  constexpr auto coefficient = 2.7e-20;
  constexpr auto gauge_stress = 1.3e4;
  for (const auto power : {1.0, 3.0, 4.5})
    EXPECT_TRUE(close(Kernels::computeCreepRate(law(power), coefficient, gauge_stress),
                      coefficient * std::pow(gauge_stress, power)));
}

TEST(PorousViscoplasticityKernels, PopulationDerivatives)
{
  constexpr auto gauge_stress = 2.1e8;
  constexpr auto equiv_stress = 1.2e8;
  const auto pore_porosity = PorePorosityState{0.08, 0.13};
  const auto state = twoPopulationState(0.0, {3.0e7, -1.0e7}, {-2.0e7, 4.0e7});

  for (const auto power : {1.0, 3.0, 4.5})
  {
    SCOPED_TRACE("n = " + std::to_string(power));
    const auto flow = Kernels::computeLpsDerivatives<2>(
        gauge_stress, state, equiv_stress, pore_porosity, law(power), false);
    const auto full = Kernels::computeLpsDerivatives<2>(
        gauge_stress, state, equiv_stress, pore_porosity, law(power));

    // First-order derivatives must not depend on whether second derivatives are requested.
    EXPECT_TRUE(close(flow.F_lambda, full.F_lambda));
    EXPECT_TRUE(close(flow.F_p, full.F_p));
    for (const auto population_index : make_range(2u))
      EXPECT_TRUE(
          close(flow.population_F_p[population_index], full.population_F_p[population_index]));

    if (power != 1.0)
      continue;

    const auto zero_pressure_curvature =
        pore_porosity[0] * 2.0 * beta_squared / Utility::pow<2>(gauge_stress);
    EXPECT_TRUE(close(full.population_F_p[0], 0.0));
    EXPECT_TRUE(close(full.population_F_lambdap[0], 0.0));
    EXPECT_TRUE(close(full.population_F_pp[0], zero_pressure_curvature));
    EXPECT_TRUE(
        close(full.population_F_pporosity[0][0],
              zero_pressure_curvature * state.populations[0].deffective_hydro_dporosity[0]));
  }
}

TEST(PorousViscoplasticityKernels, PopulationProjection)
{
  const auto unconstrained = PorePorosityState{0.02, -0.01};
  const auto pore_porosity_begin = PorePorosityState{0.08, 0.12};
  // Proportional dilution d_i = f_old f_i,begin / f_begin with f_old = 0.2.
  const auto dilution_coefficient = PorePorosityState{0.08, 0.12};
  // Proportional floors for a total minimum porosity of 0.05.
  const auto floor = PorePorosityState{0.02, 0.03};

  using FloorSet = std::array<bool, 2>;
  for (const auto & floor_active :
       {FloorSet{false, false}, FloorSet{true, false}, FloorSet{false, true}, FloorSet{true, true}})
  {
    const auto increment =
        Kernels::projectPopulationVolumetricIncrement<2>(
            unconstrained, pore_porosity_begin, floor, dilution_coefficient, floor_active)
            .population_volumetric_increment;
    const auto total_increment = increment[0] + increment[1];
    for (const auto i : make_range(2u))
      // An active population lands exactly on its floor; a free population keeps its increment.
      if (floor_active[i])
        EXPECT_TRUE(close(increment[i] - dilution_coefficient[i] * total_increment,
                          floor[i] - pore_porosity_begin[i]));
      else
        EXPECT_TRUE(close(increment[i], unconstrained[i]));
  }
}

TEST(PorousViscoplasticityKernels, EdgeStateSampling)
{
  struct EdgeSample
  {
    Real porosity;
    Real population_0_fraction;
    Real pressure_ratio;
    Real equivalent_stress_ratio;
    Real pressure_derivative_ratio;
  };

  constexpr auto gauge_stress = 1.0e8;
  // Dimensionless samples pair pure/near-pure/mixed populations with tiny through near-unit
  // porosity, exact/tiny/moderate/large signed pressure drive, exact/tiny/deviatoric drive, and
  // signed pressure derivatives. The fixed gauge stress supplies units without changing ratios.
  const std::array<EdgeSample, 8> samples = {{{1.0e-12, 0.0, 0.0, 0.0, 0.0},
                                              {1.0e-12, 1.0, 1.0e-12, 1.0e-12, 2.0},
                                              {0.05, 1.0e-10, -1.0e-12, 0.25, -2.0},
                                              {0.05, 1.0 - 1.0e-10, 1.0, 2.0, 0.0},
                                              {0.5, 0.5, -1.0, 0.0, 2.0},
                                              {0.5, 0.0, 100.0, 0.25, -2.0},
                                              {0.95, 1.0, -100.0, 2.0, 2.0},
                                              {0.95, 0.5, 0.0, 1.0e-12, -2.0}}};

  for (const auto power : {1.0, 3.0, 4.5})
  {
    const auto lps_law = law(power);
    for (const auto & sample : samples)
    {
      SCOPED_TRACE("n = " + std::to_string(power) + ", f = " + std::to_string(sample.porosity) +
                   ", population_0_fraction = " + std::to_string(sample.population_0_fraction) +
                   ", p/Lambda = " + std::to_string(sample.pressure_ratio) +
                   ", q/Lambda = " + std::to_string(sample.equivalent_stress_ratio) +
                   ", (dp/df)/Lambda = " + std::to_string(sample.pressure_derivative_ratio));
      const auto pressure = sample.pressure_ratio * gauge_stress;
      const auto pressure_derivative = sample.pressure_derivative_ratio * gauge_stress;
      const auto equiv_stress = sample.equivalent_stress_ratio * gauge_stress;

      const auto scalar_state =
          HydrostaticStressState::onePopulation(pressure, pressure_derivative);
      const auto scalar = Kernels::computeLpsDerivatives<1>(
          gauge_stress, scalar_state, equiv_stress, {sample.porosity}, lps_law);
      for (const auto value : {scalar.F_lambda,
                               scalar.F_p,
                               scalar.F_q,
                               scalar.F_porosity[0],
                               scalar.F_lambdalambda,
                               scalar.F_lambdap,
                               scalar.F_lambdaq,
                               scalar.F_lambdaporosity[0],
                               scalar.F_pp,
                               scalar.F_pporosity[0]})
        EXPECT_TRUE(std::isfinite(value));
      auto scalar_derivative = Real(0.0);
      EXPECT_TRUE(std::isfinite(Kernels::computeGaugeResidual<Real>(
          equiv_stress, gauge_stress, scalar_state, sample.porosity, lps_law, scalar_derivative)));
      EXPECT_TRUE(std::isfinite(scalar_derivative));

      auto state = HydrostaticStressState{};
      state.population_count = 2;
      state.populations[0].fraction = sample.population_0_fraction;
      state.populations[0].effective_hydro_stress = pressure;
      state.populations[0].deffective_hydro_dporosity = {pressure_derivative,
                                                         -0.5 * pressure_derivative};
      state.populations[1].fraction = 1.0 - sample.population_0_fraction;
      state.populations[1].effective_hydro_stress = -0.5 * pressure;
      state.populations[1].deffective_hydro_dporosity = {0.25 * pressure_derivative,
                                                         -pressure_derivative};
      const auto pore_porosity =
          PorePorosityState{sample.population_0_fraction * sample.porosity,
                            (1.0 - sample.population_0_fraction) * sample.porosity};

      const auto flow = Kernels::computeLpsDerivatives<2>(
          gauge_stress, state, equiv_stress, pore_porosity, lps_law, false);
      const auto full = Kernels::computeLpsDerivatives<2>(
          gauge_stress, state, equiv_stress, pore_porosity, lps_law);
      for (const auto value : {full.F_lambda,
                               full.F_p,
                               full.F_q,
                               full.F_lambdalambda,
                               full.F_lambdap,
                               full.F_lambdaq,
                               full.F_pp,
                               full.F_porosity[0],
                               full.F_porosity[1],
                               full.F_lambdaporosity[0],
                               full.F_lambdaporosity[1],
                               full.F_pporosity[0],
                               full.F_pporosity[1],
                               full.population_F_p[0],
                               full.population_F_p[1],
                               full.population_F_lambdap[0],
                               full.population_F_lambdap[1],
                               full.population_F_pp[0],
                               full.population_F_pp[1],
                               full.population_F_pporosity[0][0],
                               full.population_F_pporosity[0][1],
                               full.population_F_pporosity[1][0],
                               full.population_F_pporosity[1][1]})
        EXPECT_TRUE(std::isfinite(value));

      // The mixture derivatives are sums of the population contributions.
      EXPECT_TRUE(close(flow.F_lambda, full.F_lambda));
      EXPECT_TRUE(close(flow.F_p, full.F_p));
      EXPECT_TRUE(close(full.F_p, full.population_F_p[0] + full.population_F_p[1]));
      EXPECT_TRUE(
          close(full.F_lambdap, full.population_F_lambdap[0] + full.population_F_lambdap[1]));
      EXPECT_TRUE(close(full.F_pp, full.population_F_pp[0] + full.population_F_pp[1]));
      for (const auto porosity_index : make_range(2u))
        EXPECT_TRUE(close(full.F_pporosity[porosity_index],
                          full.population_F_pporosity[0][porosity_index] +
                              full.population_F_pporosity[1][porosity_index]));

      auto derivative = Real(0.0);
      EXPECT_TRUE(std::isfinite(Kernels::computeGaugeResidual<Real>(
          equiv_stress, gauge_stress, state, sample.porosity, lps_law, derivative)));
      EXPECT_TRUE(std::isfinite(derivative));
    }

    // The two-population solver requires positive total porosity, but the scalar formulation
    // admits f = 0.
    const auto dense = Kernels::computeLpsDerivatives<1>(
        gauge_stress,
        HydrostaticStressState::onePopulation(gauge_stress, -2.0 * gauge_stress),
        2.0 * gauge_stress,
        {0.0},
        lps_law);
    for (const auto value : {dense.F_lambda,
                             dense.F_p,
                             dense.F_q,
                             dense.F_porosity[0],
                             dense.F_lambdalambda,
                             dense.F_lambdap,
                             dense.F_lambdaq,
                             dense.F_lambdaporosity[0],
                             dense.F_pp,
                             dense.F_pporosity[0]})
      EXPECT_TRUE(std::isfinite(value));
  }
}

TEST(PorousViscoplasticityKernels, GaugeRootAtHighPressureTinyPorosity)
{
  // A local-solve failure state with very high pore pressure at nearly zero porosity.
  constexpr auto p = 4.76735e10;
  constexpr auto q = 4.12886e6;
  constexpr auto f = 1.0e-10;
  const auto state = HydrostaticStressState::onePopulation(p, 0.0);

  // (n, reference root from an independent bracketed solve, accuracy of the asymptotic estimate)
  for (const auto & [power, root, estimate_tolerance] : std::array<std::tuple<Real, Real, Real>, 2>{
           {{1.0, 4.1903289236e6, 2.0e-2}, {3.0, 9.928110618e7, 2.0e-3}}})
  {
    SCOPED_TRACE("n = " + std::to_string(power));
    auto dF_dlambda = Real(0.0);
    const auto F = Kernels::computeGaugeResidual<Real>(q, root, state, f, law(power), dF_dlambda);
    // The reference roots are accurate to a relative 3e-10.
    EXPECT_LE(std::abs(F), 3.0e-10 * std::abs(root * dF_dlambda));
    EXPECT_TRUE(
        close(Kernels::asymptoticGaugeStress(q, state, f, law(power)), root, estimate_tolerance));
  }
  // The stress scale max(|p|, q) alone would start the n = 3 solve two decades from its root.
  EXPECT_GT(std::max(std::abs(p), q) / 9.928110618e7, 100.0);
}

TEST(PorousViscoplasticityKernels, GaugeDerivativesMatchFiniteDifferences)
{
  /*
   * Central differences of the gauge residual verify the first partial derivatives, and central
   * differences of those verify the second partials used by the analytical local Jacobian. A
   * derivative of G with respect to x is compared relative to max(|dG/dx|, G_scale / |x|), where
   * G_scale is the natural magnitude of G (1 for the dimensionless F, 1 / Lambda for F_lambda and
   * F_p), so negligible couplings are compared against the scale of G itself.
   */
  const auto fd_close =
      [](const Real analytic, const Real numeric, const Real x, const Real function_scale)
  {
    const auto scale =
        std::max({std::abs(analytic), std::abs(numeric), function_scale / std::abs(x)});
    const auto error = std::abs(analytic - numeric) / scale;
    // Bounds the central-difference truncation error of the steps below.
    if (error <= 1.0e-5)
      return ::testing::AssertionSuccess();
    return ::testing::AssertionFailure()
           << "analytic = " << analytic << ", finite difference = " << numeric
           << ", scaled error = " << error;
  };
  // Coordinates (Lambda, p, q, f) of the one-population gauge residual.
  using Coordinates = std::array<Real, 4>;
  const auto central = [](const auto & g, const Coordinates & x, const unsigned int i, const Real h)
  {
    auto plus = x;
    auto minus = x;
    plus[i] += h;
    minus[i] -= h;
    return (g(plus) - g(minus)) / (2.0 * h);
  };

  for (const auto power : {1.0, 3.0, 4.5})
    for (const auto log_p : {6.0, 8.0, 10.7})
      for (const auto sign : {-1.0, 1.0})
        for (const auto log_q : {5.5, 7.0, 9.0})
          for (const auto log_f : {-9.5, -4.0, -0.35})
          {
            const auto p = sign * std::pow(10.0, log_p);
            const auto q = std::pow(10.0, log_q);
            const auto f = std::pow(10.0, log_f);
            SCOPED_TRACE("n = " + std::to_string(power) + ", p = " + std::to_string(p) +
                         ", q = " + std::to_string(q) + ", f = " + std::to_string(f));
            const auto lps_law = law(power);
            const auto F = [&lps_law](const Coordinates & x)
            {
              auto dF_dlambda = Real(0.0);
              return Kernels::computeGaugeResidual<Real>(
                  x[2],
                  x[0],
                  HydrostaticStressState::onePopulation(x[1], 0.0),
                  x[3],
                  lps_law,
                  dF_dlambda);
            };
            const auto D = [&lps_law](const Coordinates & x)
            {
              return Kernels::computeLpsDerivatives<1>(
                  x[0], HydrostaticStressState::onePopulation(x[1], 0.0), x[2], {x[3]}, lps_law);
            };
            const auto F_lambda = [&D](const Coordinates & x) { return D(x).F_lambda; };
            const auto F_p = [&D](const Coordinates & x) { return D(x).F_p; };

            // Evaluate near the root, where the local solve uses these derivatives.
            const auto lambda = Kernels::asymptoticGaugeStress(
                q, HydrostaticStressState::onePopulation(p, 0.0), f, lps_law);
            const auto x = Coordinates{lambda, p, q, f};
            const auto h =
                Coordinates{2.0e-5 * lambda, 1.0e-3 * std::abs(p), 2.0e-5 * q, 5.0e-2 * f};
            const auto d = D(x);

            const auto first_scale = 1.0 / lambda;
            EXPECT_TRUE(fd_close(d.F_lambda, central(F, x, 0, h[0]), lambda, 1.0));
            EXPECT_TRUE(fd_close(d.F_p, central(F, x, 1, h[1]), p, 1.0));
            EXPECT_TRUE(fd_close(d.F_q, central(F, x, 2, h[2]), q, 1.0));
            EXPECT_TRUE(fd_close(d.F_porosity[0], central(F, x, 3, h[3]), f, 1.0));
            EXPECT_TRUE(
                fd_close(d.F_lambdalambda, central(F_lambda, x, 0, h[0]), lambda, first_scale));
            EXPECT_TRUE(fd_close(d.F_lambdap, central(F_lambda, x, 1, h[1]), p, first_scale));
            EXPECT_TRUE(fd_close(d.F_lambdaq, central(F_lambda, x, 2, h[2]), q, first_scale));
            EXPECT_TRUE(
                fd_close(d.F_lambdaporosity[0], central(F_lambda, x, 3, h[3]), f, first_scale));
            EXPECT_TRUE(fd_close(d.F_pp, central(F_p, x, 1, h[1]), p, first_scale));
            EXPECT_TRUE(fd_close(d.F_pporosity[0], central(F_p, x, 3, h[3]), f, first_scale));
          }
}
