//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "Moose.h"

#include "libmesh/libmesh_common.h"

namespace LevelSet
{
/**
 * The smoothed sign of a level set, 2 H - 1, where H is the sine-smoothed Heaviside function of
 * Osher and Fedkiw (2003), used by Quezada de Luna et al. (2019): it goes from -1 to 1 across
 * |phi| < epsilon.
 */
template <typename T>
T
smoothedSign(const T & phi, const Real epsilon)
{
  if (phi <= -epsilon)
    return -1;
  if (phi >= epsilon)
    return 1;
  // Unqualified, so that the AD type finds its own sin
  using std::sin;
  return phi / epsilon + sin(libMesh::pi * phi / epsilon) / libMesh::pi;
}
}
