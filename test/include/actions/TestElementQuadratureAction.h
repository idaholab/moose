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
 * Installs a TestElementQuadrature in the problem through the quadrature interface shared with
 * XFEM.
 */
class TestElementQuadratureAction : public Action
{
public:
  static InputParameters validParams();

  TestElementQuadratureAction(const InputParameters & params);

  void act() override;
};
