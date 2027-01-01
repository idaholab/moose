//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SWELongitudeLatitudeFunction.h"

registerMooseObject("ShallowWaterApp", SWELongitudeLatitudeFunction);

InputParameters
SWELongitudeLatitudeFunction::validParams()
{
  InputParameters params = Function::validParams();
  params.addClassDescription(
      "Evaluates a function of east longitude and latitude in degrees at a point given in "
      "Earth-centered Earth-fixed Cartesian coordinates.");
  params.addRequiredParam<FunctionName>(
      "function",
      "Function that takes the east longitude in degrees, between -180 and 180, as x and the "
      "latitude in degrees, between -90 and 90, as y");
  return params;
}

SWELongitudeLatitudeFunction::SWELongitudeLatitudeFunction(const InputParameters & parameters)
  : Function(parameters), FunctionInterface(this), _function(getFunction("function"))
{
}

Real
SWELongitudeLatitudeFunction::value(Real t, const Point & p) const
{
  const Real degree = libMesh::pi / 180;
  const Real longitude = std::atan2(p(1), p(0)) / degree;
  const Real latitude = std::atan2(p(2), std::hypot(p(0), p(1))) / degree;
  return _function.value(t, Point(longitude, latitude, 0));
}
