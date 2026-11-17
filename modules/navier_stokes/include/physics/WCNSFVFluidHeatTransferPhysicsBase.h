//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "NavierStokesPhysicsBase.h"
#include "WCNSFVCoupledAdvectionPhysicsHelper.h"
#include "NS.h"

#define registerWCNSFVFluidHeatTransferPhysicsBaseTasks(app_name, derived_name)                    \
  registerMooseAction(app_name, derived_name, "get_turbulence_physics");                           \
  registerMooseAction(app_name, derived_name, "add_variables_physics");                            \
  registerMooseAction(app_name, derived_name, "add_ics_physics");                                  \
  registerMooseAction(app_name, derived_name, "add_fv_kernel");                                    \
  registerMooseAction(app_name, derived_name, "add_fv_bc");                                        \
  registerMooseAction(app_name, derived_name, "add_materials_physics")

/**
 * Creates all the objects needed to solve the Navier Stokes energy equation
 */
class WCNSFVFluidHeatTransferPhysicsBase : public NavierStokesPhysicsBase,
                                           public WCNSFVCoupledAdvectionPhysicsHelper
{
public:
  static InputParameters validParams();

  WCNSFVFluidHeatTransferPhysicsBase(const InputParameters & parameters);

  /// Get the name of the fluid temperature variable
  const VariableName & getFluidTemperatureName() const { return _fluid_temperature_name; }
  /**
   * Name of the variable the energy equation is actually solved for. This is the temperature
   * unless 'solve_for_enthalpy' is set, in which case it is the specific enthalpy. Anything adding
   * a source to the energy equation has to target this rather than the temperature, since with
   * that parameter set the temperature is not a solver variable at all.
   */
  const VariableName & getFluidEnergyVariableName() const;

  /// Get the name of the specific heat material property
  const MooseFunctorName & getSpecificHeatName() const { return _specific_heat_name; }
  MooseFunctorName getSpecificEnthalpyName() const { return NS::specific_enthalpy; }
  const std::vector<MooseFunctorName> & getThermalConductivityName() const
  {
    return _thermal_conductivity_name;
  }

  /// Get the ambient convection parameters for parameter checking
  const std::vector<std::vector<SubdomainName>> & getAmbientConvectionBlocks() const
  {
    return _ambient_convection_blocks;
  }
  /// Name of the ambient convection heat transfer coefficients for each block-group
  const std::vector<MooseFunctorName> & getAmbientConvectionHTCs() const
  {
    return _ambient_convection_alpha;
  }

  /// Whether the physics is actually creating the heat equation
  bool hasEnergyEquation() const { return _has_energy_equation; }
  /// Whether the physics solves for the specific enthalpy instead of the fluid temperature
  bool solveForEnthalpy() const { return _solve_for_enthalpy; }

protected:
  void actOnAdditionalTasks() override;
  void addInitialConditions() override;
  void addFVKernels() override;
  void addFVBCs() override;

  unsigned short getNumberAlgebraicGhostingLayersNeeded() const override;

  /**
   * Functions adding kernels for the incompressible / weakly compressible energy equation
   */
  virtual void addEnergyTimeKernels() = 0;
  virtual void addEnergyHeatConductionKernels() = 0;
  virtual void addEnergyAdvectionKernels() = 0;
  virtual void addEnergyAmbientConvection() = 0;
  virtual void addEnergyExternalHeatSource() = 0;
  /**
   * Adds the pressure work carried by the advecting velocity. A weakly compressible formulation
   * drops it, so this does nothing unless a derived Physics implements and requests it.
   */
  virtual void addEnergyPressureWork() {}

  /// Functions adding boundary conditions for the fluid heat transfer equation.
  virtual void addEnergyInletBC() = 0;
  virtual void addEnergyWallBC() = 0;
  virtual void addEnergyOutletBC() = 0;
  virtual void addEnergySeparatorBC() = 0;

  /// Process thermal conductivity (multiple functor input options are available).
  /// Return true if we have vector thermal conductivity and false if scalar
  bool processThermalConductivity();
  /// Define the effective diffusion coefficient when:
  /// - solving with a turbulence model: k <- k+kt
  /// - solving for enthalpy: k / cp
  void defineEffectiveThermalDiffusionCoeffFunctors(const bool use_ad);

  /// A boolean to help compatibility with the old Modules/NavierStokesFV syntax
  const bool _has_energy_equation;
  /// User-selected option to solve for enthalpy
  const bool _solve_for_enthalpy;
  /// Name of the fluid specific enthalpy
  const VariableName _fluid_enthalpy_name;
  /// Fluid temperature name
  VariableName _fluid_temperature_name;
  /// Name of the specific heat material property
  MooseFunctorName _specific_heat_name;
  /// Vector of subdomain groups where we want to have different thermal conduction
  std::vector<std::vector<SubdomainName>> _thermal_conductivity_blocks;
  /// Name of the thermal conductivity functor for each block-group
  std::vector<MooseFunctorName> _thermal_conductivity_name;

  /// Vector of subdomain groups where we want to have different ambient convection
  std::vector<std::vector<SubdomainName>> _ambient_convection_blocks;
  /// Name of the ambient convection heat transfer coefficients for each block-group
  std::vector<MooseFunctorName> _ambient_convection_alpha;
  /// Name of the solid domain temperature for each block-group
  std::vector<MooseFunctorName> _ambient_temperature;

  /// Energy inlet boundary types
  MultiMooseEnum _energy_inlet_types;
  /// Functors describing the inlet boundary values. See energy_inlet_types for what the functors actually represent
  std::vector<MooseFunctorName> _energy_inlet_functors;
  /// Energy wall boundary types
  MultiMooseEnum _energy_wall_types;
  /// Functors describing the wall boundary values. See energy_wall_types for what the functors actually represent
  std::vector<MooseFunctorName> _energy_wall_functors;
};

inline const VariableName &
WCNSFVFluidHeatTransferPhysicsBase::getFluidEnergyVariableName() const
{
  return _solve_for_enthalpy ? _fluid_enthalpy_name : _fluid_temperature_name;
}
