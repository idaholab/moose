//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosDiffusion.h"

/**
 * Testing object that disallows multiple variables and array variables
 */
class KokkosSingleVariableDiffusion : public KokkosDiffusion
{
public:
  static InputParameters validParams();

  KokkosSingleVariableDiffusion(const InputParameters & parameters);
};
