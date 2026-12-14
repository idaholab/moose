//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "FunctorMaterial.h"
#include "DerivativeMaterialPropertyNameInterface.h"
#include "Function.h"

class SinglePhaseFluidProperties;
class Function;

/**
 * Computes fluid properties in (P, T) formulation using functor material properties
 */
template <bool is_ad>
class GeneralFunctorFluidPropsTempl : public FunctorMaterial,
                                      public DerivativeMaterialPropertyNameInterface
{
public:
  static InputParameters validParams();
  GeneralFunctorFluidPropsTempl(const InputParameters & parameters);

protected:
  /// Time derivative of the fluid temperature, from the 'T_fluid_dot' functor if provided
  template <typename SpaceArg>
  GenericReal<is_ad> fluidTemperatureDot(const SpaceArg & r, const Moose::StateArg & t) const;

  const SinglePhaseFluidProperties & _fluid;

  /// Porosity
  const Moose::Functor<GenericReal<is_ad>> & _eps;

  /**
   * Characteristic length $d$ used in computing the Reynolds number
   * $Re=\rho_fVd/\mu_f$.
   */
  const Moose::Functor<Real> & _d;

  /// Whether the input pressure is the dynamic pressure
  const bool _pressure_is_dynamic;
  /// Where the static pressure rho*g*(z-z0) term is 0
  const Point _reference_pressure_point;
  /// The value of pressure at that point
  const Real _reference_pressure_value;
  /// The gravity vector
  const Point _gravity_vec;

  /// variables
  const Moose::Functor<GenericReal<is_ad>> & _pressure;
  const Moose::Functor<GenericReal<is_ad>> & _T_fluid;
  /// Fluid temperature time derivative, for when the temperature functor does not provide one
  const Moose::Functor<GenericReal<is_ad>> * const _T_fluid_dot;
  const Moose::Functor<GenericReal<is_ad>> & _speed;

  /// A parameter to force definition of a functor material property for density
  const bool _force_define_density;

  /// Density as a functor, which could be from the variable set or the property
  const Moose::Functor<GenericReal<is_ad>> & _rho;

  /// Function to ramp down the viscosity, useful for relaxation transient
  const Function & _mu_rampdown;

  /// Whether to neglect the contributions to the Jacobian of the density time derivative
  const bool _neglect_derivatives_of_density_time_derivative;

  /// Name to use for density functor
  const MooseFunctorName & _density_name;
  /// Name to use for the dynamic viscosity functor
  const MooseFunctorName & _dynamic_viscosity_name;
  /// Name to use for the specific heat functor
  const MooseFunctorName & _specific_heat_name;
  /// Name to use for the thermal conductivity functor
  const MooseFunctorName & _thermal_conductivity_name;

  using DerivativeMaterialPropertyNameInterface::derivativePropertyNameFirst;
  using UserObjectInterface::getUserObject;
};

typedef GeneralFunctorFluidPropsTempl<false> NonADGeneralFunctorFluidProps;
typedef GeneralFunctorFluidPropsTempl<true> GeneralFunctorFluidProps;
