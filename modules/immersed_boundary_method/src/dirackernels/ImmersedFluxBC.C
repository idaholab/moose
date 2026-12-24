//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ImmersedFluxBC.h"
#include "Function.h"

registerMooseObject("ImmersedBoundaryMethodApp", ImmersedFluxBC);

InputParameters
ImmersedFluxBC::validParams()
{
  InputParameters params = ImmersedSurfaceKernelBase::validParams();
  params.addClassDescription(
      "Prescribes k grad(u) dot n with the outward normal on an immersed surface.");
  params.addParam<MooseFunctorName>(
      "flux", "Prescribed flux k grad u . n, with n pointing out of the physical domain.");
  params.addParam<FunctionName>(
      "flux_vector",
      "Prescribed flux vector k grad u; its component along the surface normal is imposed.");
  return params;
}

ImmersedFluxBC::ImmersedFluxBC(const InputParameters & parameters)
  : ImmersedSurfaceKernelBase(parameters),
    _flux(isParamValid("flux") ? &getFunctor<ADReal>("flux") : nullptr),
    _flux_vector(isParamValid("flux_vector") ? &getFunction("flux_vector") : nullptr)
{
  if (!_flux == !_flux_vector)
    paramError("flux", "Specify exactly one of 'flux' and 'flux_vector'.");
}

void
ImmersedFluxBC::initialSetup()
{
  ImmersedSurfaceKernelBase::initialSetup();
  _contrast = interfaceContrast();
}

ADReal
ImmersedFluxBC::computeQpResidual()
{
  // The test function loop is innermost, so the flux is evaluated once per point
  if (_i == 0)
  {
    if (_flux)
    {
      const Moose::ElemPointArg arg{_current_elem, _current_point, false};
      _q = surfaceRule().weight * (*_flux)(arg, determineState());
    }
    else
      _q = _flux_vector->vectorValue(_t, _current_point) * surfaceRule().weighted_normal;
  }
  return -_contrast * _q * _test[_i][_qp];
}
