//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

// MOOSE includes
#include "LevelSetSlottedDisk.h"

registerMooseObject("LevelSetApp", LevelSetSlottedDisk);

InputParameters
LevelSetSlottedDisk::validParams()
{
  InputParameters params = Function::validParams();
  params.addClassDescription("The signed distance of the slotted disk of Zalesak, positive inside "
                             "the disk, with the slot opening toward -y.");
  params.addParam<RealVectorValue>(
      "center", RealVectorValue(0.5, 0.75, 0), "The center of the disk.");
  params.addRequiredParam<Real>("radius", "The radius of the disk.");
  params.addRequiredParam<Real>("slot_width", "The width of the slot.");
  params.addRequiredParam<Real>("slot_depth",
                                "How far the slot reaches up from the bottom edge of the disk.");
  return params;
}

LevelSetSlottedDisk::LevelSetSlottedDisk(const InputParameters & parameters)
  : Function(parameters),
    _center(getParam<RealVectorValue>("center")),
    _radius(getParam<Real>("radius")),
    _slot_width(getParam<Real>("slot_width")),
    _slot_depth(getParam<Real>("slot_depth"))
{
}

namespace
{
/**
 * The signed distance to the slot rectangle, positive outside it. The rectangle is
 * x = cx +- w / 2 and y = cy - R - w to cy - R + depth, so that it reaches w below the disk and
 * cuts it cleanly.
 */
template <typename T, typename P>
T
slotDistance(const P & p, const RealVectorValue & center, Real radius, Real width, Real depth)
{
  using std::abs;
  using std::hypot;
  using std::max;
  using std::min;
  const Real y_mid = center(1) - radius + (depth - width) / 2;
  const Real half = (depth + width) / 2;
  const T qx = abs(p(0) - center(0)) - width / 2;
  const T qy = abs(p(1) - y_mid) - half;
  return hypot(max(qx, T(0)), max(qy, T(0))) + min(max(qx, qy), T(0));
}
}

Real
LevelSetSlottedDisk::value(Real /*t*/, const Point & p) const
{
  const Real disk = _radius - (p - _center).norm();
  return std::min(disk, slotDistance<Real>(p, _center, _radius, _slot_width, _slot_depth));
}

ADReal
LevelSetSlottedDisk::value(const ADReal & /*t*/, const ADPoint & p) const
{
  using std::min;
  const ADReal disk = _radius - (p - _center).norm();
  return min(disk, slotDistance<ADReal>(p, _center, _radius, _slot_width, _slot_depth));
}
