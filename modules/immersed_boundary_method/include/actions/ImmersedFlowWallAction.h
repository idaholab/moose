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
 * Builds every object of one immersed no slip or moving wall for incompressible flow: the viscous
 * Nitsche terms, the pressure traction and the pressure adjoint term of each velocity component,
 * and the optional ghost penalties. These terms are not independent - they share a surface, a
 * viscosity and one Nitsche formulation, and omitting or mispairing any of them makes the wall
 * inconsistent - so the action creates them together from one set of values.
 */
class ImmersedFlowWallAction : public Action
{
public:
  static InputParameters validParams();

  ImmersedFlowWallAction(const InputParameters & params);

  void act() override;

protected:
  /// Object name prefix taken from the input block, with the syntax separator removed
  std::string prefix() const;

  /// Velocity variables, one per active component in x, y, z order
  const std::vector<NonlinearVariableName> _velocities;
};
