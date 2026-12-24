//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SWEFVFrictionSource.h"
#include "SWEFluxUtils.h"

registerMooseObject("ShallowWaterApp", SWEFVFrictionSource);

InputParameters
SWEFVFrictionSource::validParams()
{
  InputParameters params = FVElementalKernel::validParams();
  params.addClassDescription(
      "Manning bed friction in a momentum equation of the shallow water equations. The kernel "
      "acts on the momentum component given by its variable.");
  params.addRequiredParam<MooseFunctorName>("h", "Water depth");
  params.addRequiredParam<MooseFunctorName>("hu", "x-momentum per unit area, h*u");
  params.addRequiredParam<MooseFunctorName>("hv", "y-momentum per unit area, h*v");
  params.addParam<MooseFunctorName>(
      "hw", "z-momentum per unit area, h*w, on a surface mesh embedded in three dimensions");
  params.addRequiredParam<MooseFunctorName>("manning_coefficient",
                                            "Manning roughness coefficient n");
  // standard acceleration of gravity in m/s^2
  params.addParam<MooseFunctorName>("gravity", "9.81", "Gravitational acceleration");
  // a depth of one micrometer in SI units, far below any resolved flow depth
  params.addRangeCheckedParam<Real>(
      "dry_depth",
      1e-6,
      "dry_depth>0",
      "Water depth below which the velocity is reduced continuously to zero instead of being the "
      "ratio of momentum and depth");
  params.addParam<bool>(
      "limit_to_time_step",
      false,
      "Limit the decay rate of the momentum to the inverse of the time step size, so that "
      "friction at most brings the flow to rest within one step. This keeps explicit time "
      "integration stable in very shallow water.");
  return params;
}

SWEFVFrictionSource::SWEFVFrictionSource(const InputParameters & params)
  : FVElementalKernel(params),
    _h(getFunctor<ADReal>("h")),
    _hu(getFunctor<ADReal>("hu")),
    _hv(getFunctor<ADReal>("hv")),
    _hw(isParamValid("hw") ? &getFunctor<ADReal>("hw") : nullptr),
    _n(getFunctor<ADReal>("manning_coefficient")),
    _g(getFunctor<ADReal>("gravity")),
    _hu_name(getParam<MooseFunctorName>("hu")),
    _hv_name(getParam<MooseFunctorName>("hv")),
    _dry_depth(getParam<Real>("dry_depth")),
    _limit_to_time_step(getParam<bool>("limit_to_time_step"))
{
  if (_var.name() != _hu_name && _var.name() != _hv_name &&
      !(_hw && _var.name() == getParam<MooseFunctorName>("hw")))
    paramError("variable",
               "The kernel must act on one of the momentum variables 'hu', 'hv' or 'hw'.");
}

ADReal
SWEFVFrictionSource::computeQpResidual()
{
  using std::pow;
  using std::sqrt;

  const auto elem_arg = makeElemArg(_current_elem);
  const auto time = determineState();

  SWE::State<ADReal> state;
  state.h = _h(elem_arg, time);
  if (MetaPhysicL::raw_value(state.h) <= 0)
    return 0;
  state.q = {_hu(elem_arg, time), _hv(elem_arg, time), _hw ? (*_hw)(elem_arg, time) : ADReal(0)};

  // |u| u_i is continuously differentiable with a vanishing gradient at u = 0, but the derivative
  // of the square root is singular there. Returning a zero without derivatives at rest is
  // therefore the exact residual and Jacobian, and no regularization of |u| is needed.
  const auto u = SWE::velocity(state, _dry_depth);
  const ADReal u_sq = u * u;
  if (MetaPhysicL::raw_value(u_sq) == 0)
    return 0;

  // momentum component of the kernel's variable
  const auto i = _var.name() == _hu_name ? 0 : (_var.name() == _hv_name ? 1 : 2);

  const auto n = _n(elem_arg, time);
  // Decay rate of the momentum. The Manning friction slope n^2 |u| u / h^(4/3) times g h is the
  // source g n^2 |u| u / h^(1/3) = rate * h u. With the desingularized velocity the source
  // vanishes continuously with the depth.
  ADReal rate = _g(elem_arg, time) * n * n * sqrt(u_sq) / pow(state.h, 4.0 / 3.0);
  // A forward Euler step multiplies the momentum by 1 - rate * dt, which reverses the flow for
  // rate * dt > 1 and is unstable for rate * dt > 2.
  if (_limit_to_time_step && MetaPhysicL::raw_value(rate) * _dt > 1)
    rate = 1 / _dt;
  return rate * state.h * u(i);
}
