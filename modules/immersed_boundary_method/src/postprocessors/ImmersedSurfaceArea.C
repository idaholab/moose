//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ImmersedSurfaceArea.h"
#include "ImmersedSurfaceQuadrature.h"

registerMooseObject("ImmersedBoundaryMethodApp", ImmersedSurfaceArea);

InputParameters
ImmersedSurfaceArea::validParams()
{
  InputParameters params = GeneralPostprocessor::validParams();
  params.addClassDescription(
      "Reports the measure of an immersed surface integrated by its surface quadrature.");
  params.addRequiredParam<UserObjectName>("surface_quadrature",
                                          "ImmersedSurfaceQuadrature on the immersed surface.");
  return params;
}

ImmersedSurfaceArea::ImmersedSurfaceArea(const InputParameters & parameters)
  : GeneralPostprocessor(parameters),
    _surface(getUserObject<ImmersedSurfaceQuadrature>("surface_quadrature"))
{
}

Real
ImmersedSurfaceArea::getValue() const
{
  return _surface.surfaceMeasure();
}
