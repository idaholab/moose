//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ADMHDFormLossFunctorMaterial.h"
#include "ScalarCoupleable.h"
#include "SinglePhaseFluidProperties.h"

registerMooseObject("ThermalHydraulicsApp", ADMHDFormLossFunctorMaterial);

InputParameters
ADMHDFormLossFunctorMaterial::validParams()
{
  InputParameters params = FunctorMaterial::validParams();
  params.addClassDescription("Computes forms loss coefficient using RELAP/ATHENA MHD model.");
  params.addParam<MooseFunctorName>(
      "K_name",
      "Name of the loss coefficient functor property. Defaults to the name of this object.");
  params.addCoupledVar(
      "T_fluid", {}, "Fluid temperature of the segment. Takes a scalar variable name");
  params.addCoupledVar(
      "mass_flow_rate", {}, "Mass flow rate through the segment. Takes a scalar variable name");
  params.addCoupledVar(
      "T_fluid_inlet",
      {},
      "Fluid temperature of the nominal inlet segment/component. Takes a scalar variable name");
  params.addCoupledVar(
      "T_fluid_outlet",
      {},
      "Fluid temperature of the nominal outlet segment/component. Takes a scalar variable name");
  params.addRequiredParam<MooseFunctorName>("reference_pressure", "System reference pressure [Pa]");
  params.addRequiredParam<UserObjectName>("fluid_properties",
                                          "The name of the user object for fluid properties");
  params.addParam<UserObjectName>("reference_fp",
                                  "Liquid-phase fluid properties; see momentum kernel.");
  params.addRequiredParam<MooseFunctorName>("flow_area", "Segment/Component flow area [m^2]");
  params.addRequiredParam<MooseFunctorName>("wetted_perimeter",
                                            "Segment/Component wetted perimeter [m]");
  params.addRequiredParam<MooseFunctorName>("length", "Segment/Component length [m]");
  params.addRequiredParam<MooseFunctorName>("sigma_f", "Fluid conductivity [1/ohm*m]");
  params.addRequiredParam<MooseFunctorName>("sigma_w", "Wall conductivity [1/ohm*m]");
  params.addRequiredParam<MooseFunctorName>("wall_thickness", "Wall thickness [m]");
  params.addRequiredParam<MooseFunctorName>("field_strength", "Magnetic field strength [T]");
  return params;
}

ADMHDFormLossFunctorMaterial::ADMHDFormLossFunctorMaterial(const InputParameters & parameters)
  : FunctorMaterial(parameters),
    _fp(getUserObject<SinglePhaseFluidProperties>("fluid_properties")),
    _fp_ref(isParamValid("reference_fp") ? &getUserObjectByName<SinglePhaseFluidProperties>(
                                               getParam<UserObjectName>("reference_fp"))
                                         : nullptr),
    _T(ScalarCoupleable::adCoupledScalarValue("T_fluid")),
    _m(ScalarCoupleable::adCoupledScalarValue("mass_flow_rate")),
    _Tup(ScalarCoupleable::adCoupledScalarValue("T_fluid_inlet")),
    _Tdown(ScalarCoupleable::adCoupledScalarValue("T_fluid_outlet")),
    _Pref(getFunctor<ADReal>("reference_pressure")),
    _area(getFunctor<ADReal>("flow_area")),
    _perimeter(getFunctor<ADReal>("wetted_perimeter")),
    _length(getFunctor<ADReal>("length")),
    _sigf(getFunctor<ADReal>("sigma_f")),
    _sigw(getFunctor<ADReal>("sigma_w")),
    _tw(getFunctor<ADReal>("wall_thickness")),
    _B(getFunctor<ADReal>("field_strength"))
{
  const MooseFunctorName K_name =
      isParamValid("K_name") ? getParam<MooseFunctorName>("K_name") : MooseFunctorName(name());
  const std::set<ExecFlagType> clearance_schedule(_execute_enum.begin(), _execute_enum.end());

  addFunctorProperty<ADReal>(
      K_name,
      [this](const auto & r, const auto & t) -> ADReal
      {
        using std::abs, std::pow, std::sqrt;

        // Scalar variables have a single component
        const unsigned int i = 0;

        // Upwind the segment inlet temperature on the flow direction. The regularized sign
        // matches the momentum and energy kernels and stays finite at zero flow.
        const auto T_in = 1.0 / 2.0 * (1 - _m[i] / sqrt(_m[i] * _m[i] + 1.0e-08)) * _Tdown[i] +
                          1.0 / 2.0 * (1 + _m[i] / sqrt(_m[i] * _m[i] + 1.0e-08)) * _Tup[i];

        // Properties at the mean of the segment and upwinded inlet temperatures
        const auto Pref = _Pref(r, t);
        const auto T_avg = (_T[i] + T_in) / 2;
        const auto mu = _fp.mu_from_p_T(Pref, T_avg);
        const auto rho = _fp.rho_from_p_T(Pref, T_avg);
        const auto rho_ref = _fp_ref ? _fp_ref->rho_from_p_T(Pref, T_avg) : rho;

        const auto A = _area(r, t);
        const auto Dh = 4.0 * A / _perimeter(r, t);
        // Mass flux magnitude, as seen by the momentum kernel. The kernel multiplies K by G|G|,
        // so K must not change sign with the flow direction. The floor of 1e-3 kg/(m^2*s) only
        // keeps the division finite at zero flow; the G|G| factor in the kernel still takes the
        // loss to zero there.
        const auto G = max(abs(_m[i]) / A * rho / rho_ref, 1.0e-03);

        const auto sigf = _sigf(r, t);
        const auto B = _B(r, t);

        // Hartmann number and conductance ratio
        const auto M = B * Dh / 2.0 * sqrt(sigf / mu);
        const auto phi = 2.0 * _sigw(r, t) * _tw(r, t) / sigf / Dh;

        // Assuming circular geometry and uniform, perpendicular magnetic field for now,
        // since limited information on delta & fconfig is available otherwise.
        const auto delta = 0;
        const auto fconfig = 1;
        const auto FWF = (1 / (M - 1) + phi / (1 + phi + delta)) * fconfig * sigf * pow(B, 2);

        // FWF has units of kg/(m^3*s). Dividing 2*L*FWF by the mass flux G gives the unitless
        // coefficient expected for forms losses.
        return 2.0 * FWF * _length(r, t) / G;
      },
      clearance_schedule);
}
