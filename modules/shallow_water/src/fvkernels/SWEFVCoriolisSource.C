//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SWEFVCoriolisSource.h"
#include "SWEFluxUtils.h"

registerMooseObject("ShallowWaterApp", SWEFVCoriolisSource);

InputParameters
SWEFVCoriolisSource::validParams()
{
  InputParameters params = FVElementalKernel::validParams();
  params.addClassDescription(
      "Coriolis force in a momentum equation of the shallow water equations. The kernel acts on "
      "the momentum component given by its variable.");
  params.addRequiredParam<MooseFunctorName>("hu", "x-momentum per unit area, h*u");
  params.addRequiredParam<MooseFunctorName>("hv", "y-momentum per unit area, h*v");
  params.addParam<MooseFunctorName>(
      "hw", "z-momentum per unit area, h*w, on a surface mesh embedded in three dimensions");
  params.addRequiredParam<RealVectorValue>(
      "rotation_vector",
      "Angular velocity vector of the rotating frame. On a planar mesh only the z-component "
      "acts, which is half the Coriolis parameter.");
  return params;
}

SWEFVCoriolisSource::SWEFVCoriolisSource(const InputParameters & params)
  : FVElementalKernel(params),
    _hu(getFunctor<ADReal>("hu")),
    _hv(getFunctor<ADReal>("hv")),
    _hw(isParamValid("hw") ? &getFunctor<ADReal>("hw") : nullptr),
    _omega(getParam<RealVectorValue>("rotation_vector"))
{
  if (_var.name() == getParam<MooseFunctorName>("hu"))
    _component = 0;
  else if (_var.name() == getParam<MooseFunctorName>("hv"))
    _component = 1;
  else if (_hw && _var.name() == getParam<MooseFunctorName>("hw"))
    _component = 2;
  else
    paramError("variable",
               "The kernel must act on one of the momentum variables 'hu', 'hv' or 'hw'.");
}

ADReal
SWEFVCoriolisSource::computeQpResidual()
{
  const auto elem_arg = makeElemArg(_current_elem);
  const auto time = determineState();

  const RealVectorValue normal =
      _hw ? SWE::surfaceNormal(*_current_elem) : RealVectorValue(0, 0, 1);
  const ADRealVectorValue q(
      _hu(elem_arg, time), _hv(elem_arg, time), _hw ? (*_hw)(elem_arg, time) : ADReal(0));

  // The tangential part of the Coriolis force -2 omega x q is -2 (omega . n) n x q for a momentum
  // q tangent to the surface with unit normal n. It does not depend on the orientation of n. The
  // force is moved to the left-hand side of the momentum equation.
  return 2 * (_omega * normal) * normal.cross(q)(_component);
}
