//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "CrankNicolson.h"
#include "ImplicitEuler.h"

namespace LevelSet
{
/**
 * Whether a time integrator is implicit Euler or Crank-Nicolson, the one-step schemes under which
 * the kernels of the monolithic conservative level set method are defined.
 */
inline bool
isOneStepScheme(const TimeIntegrator * integrator)
{
  return dynamic_cast<const ImplicitEuler *>(integrator) ||
         dynamic_cast<const CrankNicolson *>(integrator);
}
}
