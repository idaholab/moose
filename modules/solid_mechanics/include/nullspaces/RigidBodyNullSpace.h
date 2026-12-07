//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "NullSpace.h"

/**
 * The rigid body modes of the displacements in the reference configuration. In Cartesian
 * coordinates these are the translations along and the rotations about the coordinate axes. In
 * axisymmetric coordinates the only mode is the translation along the axis.
 */
class RigidBodyNullSpace : public NullSpace
{
public:
  static InputParameters validParams();

  RigidBodyNullSpace(const InputParameters & parameters);

  virtual unsigned int numModes() const override
  {
    return _translations.size() + _rotations.size();
  }

  virtual Real
  value(unsigned int mode, unsigned int i, const Point & p, const THREAD_ID tid) const override;

protected:
  /// Computes the centroid of the nodes of the displacements
  virtual void setupModes() override;

private:
  /// The coordinate along which each translation mode points. Translations come before rotations.
  std::vector<unsigned int> _translations;

  /// The coordinate pair (a, b) of the plane of each rotation mode, which has displacement
  /// -(x_b - c_b) along a and (x_a - c_a) along b about the centroid c
  std::vector<std::pair<unsigned int, unsigned int>> _rotations;

  /// The center of the rotation modes. Uncentered rotations are nearly parallel to translations
  /// on a body far from the origin, and their orthonormalization then loses accuracy.
  Point _centroid;
};
