//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

// MOOSE includes
#include "Function.h"

/**
 * The signed distance of the slotted disk of Zalesak (1979), positive inside the disk.
 */
class LevelSetSlottedDisk : public Function
{
public:
  static InputParameters validParams();

  LevelSetSlottedDisk(const InputParameters & parameters);

  using Function::value;
  virtual Real value(Real /*t*/, const Point & p) const override;
  virtual ADReal value(const ADReal & /*t*/, const ADPoint & p) const override;

protected:
  /// The center of the disk
  const RealVectorValue & _center;

  /// The radius of the disk
  const Real & _radius;

  /// The width of the slot
  const Real & _slot_width;

  /// How far the slot reaches up from the bottom edge of the disk
  const Real & _slot_depth;
};
