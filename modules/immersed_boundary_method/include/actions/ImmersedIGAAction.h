//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "Action.h"

/**
 * Creates the ImmersedIGA finite cell weighting from the [ImmersedIGA] input block and registers
 * it with the problem.
 */
class ImmersedIGAAction : public Action
{
public:
  static InputParameters validParams();

  ImmersedIGAAction(const InputParameters & params);

  void act() override;
};
