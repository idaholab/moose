//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "Function.h"
#include "FunctionInterface.h"

/**
 * Evaluates a function of longitude and latitude at a point given in Earth-centered Earth-fixed
 * Cartesian coordinates (+x through the Greenwich meridian on the equator, +y through 90 degrees
 * east, +z through the north pole). The wrapped function receives the east longitude in degrees
 * as its x coordinate and the latitude in degrees as its y coordinate.
 */
class SWELongitudeLatitudeFunction : public Function, public FunctionInterface
{
public:
  static InputParameters validParams();

  SWELongitudeLatitudeFunction(const InputParameters & parameters);

  using Function::value;
  virtual Real value(Real t, const Point & p) const override;

protected:
  /// Function of (longitude, latitude) in degrees
  const Function & _function;
};
