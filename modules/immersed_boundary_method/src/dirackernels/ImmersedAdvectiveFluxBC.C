//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ImmersedAdvectiveFluxBC.h"

registerMooseObject("ImmersedBoundaryMethodApp", ImmersedAdvectiveFluxBC);

InputParameters
ImmersedAdvectiveFluxBC::validParams()
{
  InputParameters params = ImmersedSurfaceKernelBase::validParams();
  params.addClassDescription("Upwind advective boundary term on an immersed surface for a scalar "
                             "carried by a given velocity: the solution where the flow leaves the "
                             "physical domain, the inflow value where it enters.");
  params.addRequiredParam<MooseFunctorName>("velocity", "Advection velocity vector v.");
  params.addParam<MooseFunctorName>(
      "inflow_value", 0.0, "Value of the advected quantity where the flow enters.");
  return params;
}

ImmersedAdvectiveFluxBC::ImmersedAdvectiveFluxBC(const InputParameters & parameters)
  : ImmersedSurfaceKernelBase(parameters),
    _velocity(getFunctor<ADRealVectorValue>("velocity")),
    _inflow_value(getFunctor<ADReal>("inflow_value"))
{
}

void
ImmersedAdvectiveFluxBC::initialSetup()
{
  ImmersedSurfaceKernelBase::initialSetup();
  _contrast = interfaceContrast();
}

ADReal
ImmersedAdvectiveFluxBC::computeQpResidual()
{
  // The test function loop is innermost, so the point quantities are evaluated once per point
  if (_i == 0)
  {
    const Moose::ElemPointArg arg{_current_elem, _current_point, false};
    const auto state = determineState();
    const auto velocity = _velocity(arg, state);
    ADReal outgoing = 0, incoming = 0;
    bool has_inflow = false;
    for (const auto * sample : surfaceRule().samples)
    {
      const ADReal vn = velocity * sample->normal;
      if (vn >= 0)
        outgoing += sample->weight * vn;
      else
      {
        incoming += sample->weight * vn;
        has_inflow = true;
      }
    }
    _flux = outgoing * _u[_qp];
    if (has_inflow)
      _flux += incoming * _inflow_value(arg, state);
  }
  return _contrast * _flux * _test[_i][_qp];
}
