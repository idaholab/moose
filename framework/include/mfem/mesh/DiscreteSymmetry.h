//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#pragma once

#include "libmesh/ignore_warnings.h"
#include "mfem/miniapps/common/mfem-common.hpp"
#include "libmesh/restore_warnings.h"

namespace Moose::MFEM
{

/**
 Virtual base class for representing discrete symmetry transforms between equivalent vertices in a
 mesh
 */
class DiscreteSymmetry
{
public:
  DiscreteSymmetry() = default;
  virtual ~DiscreteSymmetry() = default;

  /**
   * Apply a symmetry transform from one boundary coordinate to another coordinate equivalent
   * through symmetry constraints
   */
  virtual void ApplyTransform(const mfem::Vector & coord_in, mfem::Vector & coord_out) = 0;
};

/**
 Class for representing discrete translational symmetry transforms between equivalent vertices in a
 mesh
 */
class TranslationalSymmetry : public DiscreteSymmetry
{
public:
  TranslationalSymmetry(const mfem::Vector & lattice_vector)
    : DiscreteSymmetry(), _lattice_vector(lattice_vector) {};

  virtual void ApplyTransform(const mfem::Vector & coord_in, mfem::Vector & coord_out) override;

private:
  const mfem::Vector _lattice_vector;
};

/**
 Class for representing discrete rotational symmetry transforms between equivalent vertices in a
 mesh
 */
class RotationalSymmetry : public DiscreteSymmetry
{
public:
  /**
   * The rotation axis must have three components and passes through the origin. Coordinates in
   * 2D are rotated about the origin in the xy-plane, so the axis must then be along z.
   */
  RotationalSymmetry(const unsigned int rotational_symmetry_order,
                     const mfem::Vector & rotation_axis);

  virtual void ApplyTransform(const mfem::Vector & coord_in, mfem::Vector & coord_out) override;

  // Build the 2D rotation matrix to use in the transform, when all provided points lie in a plane
  // normal to the rotation axis
  mfem::DenseMatrix Build2DRotationMatrix(const mfem::real_t & rotation_angle);

  // Build the 3D rotation matrix to use in the transform
  mfem::DenseMatrix Build3DRotationMatrix(const mfem::Vector & rotation_axis,
                                          const mfem::real_t & rotation_angle);

private:
  const mfem::real_t _rotation_angle; // radians
  const mfem::Vector _rotation_axis;
  const mfem::DenseMatrix _2d_rotation_matrix;
  const mfem::DenseMatrix _3d_rotation_matrix;
};

}

#endif
