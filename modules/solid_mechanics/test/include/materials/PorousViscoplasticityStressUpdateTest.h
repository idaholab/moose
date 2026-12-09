//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details

#pragma once

#include "PorousViscoplasticityStressUpdate.h"

/**
 * Shared test-only extension of the generic porous-LPS material.
 *
 * The extension supplies test-prescribed scalar and two-population linear pressure closures.
 * This keeps tests of the generic scalar and independent local solvers in solid_mechanics without
 * depending on gas EOS, topology, or inventory.
 */
template <bool is_ad>
class PorousViscoplasticityStressUpdateTestTempl
  : public PorousViscoplasticityStressUpdateTempl<is_ad, 2>
{
public:
  static InputParameters validParams();

  PorousViscoplasticityStressUpdateTestTempl(const InputParameters & parameters);

protected:
  using Base = PorousViscoplasticityStressUpdateTempl<is_ad, 2>;
  using PorePorosityState = typename Base::PorePorosityState;
  using HydrostaticStressState = typename Base::HydrostaticStressState;

  void initQpStatefulProperties() override;
  void propagateQpStatefulProperties() override;
  void resetIncrementalMaterialProperties() override;

  bool solveAllPorePopulations() const override;

  HydrostaticStressState
  evaluateHydrostaticStress(const GenericReal<is_ad> & matrix_hydro_stress,
                            const GenericReal<is_ad> & porosity) const override;

  PorePorosityState porePorosityState(const GenericReal<is_ad> & total_porosity) const override;

  GenericReal<is_ad>
  porePorosityFloor(unsigned int population_index,
                    const PorePorosityState & pore_porosity_begin) const override;

  HydrostaticStressState
  evaluatePorePopulationHydrostaticStress(const GenericReal<is_ad> & matrix_hydro_stress,
                                          const PorePorosityState & pore_porosity) const override;

  void porePorosityStateAccepted(const GenericRankTwoTensor<is_ad> & inelastic_strain_increment,
                                 const PorePorosityState & pore_porosity) override;

  const bool _use_prescribed_scalar_pressure;
  const Real _scalar_pressure_reference_porosity;
  const Real _scalar_pressure;
  const Real _scalar_pressure_derivative;
  const bool _use_prescribed_two_population_state;
  const Real _initial_population_0_fraction;
  const Real _test_initial_total_porosity;
  const std::vector<Real> _population_pressures;
  const std::vector<Real> _population_pressure_derivatives;
  const std::vector<Real> _population_porosity_floors;

  GenericMaterialProperty<Real, is_ad> & _test_population_0_porosity;
  const MaterialProperty<Real> & _test_population_0_porosity_old;
  GenericMaterialProperty<Real, is_ad> & _test_population_1_porosity;
  const MaterialProperty<Real> & _test_population_1_porosity_old;
  GenericMaterialProperty<Real, is_ad> & _test_population_0_effective_hydrostatic_stress;
  GenericMaterialProperty<Real, is_ad> & _test_population_1_effective_hydrostatic_stress;
};

using PorousViscoplasticityStressUpdateTest = PorousViscoplasticityStressUpdateTestTempl<false>;
using ADPorousViscoplasticityStressUpdateTest = PorousViscoplasticityStressUpdateTestTempl<true>;
