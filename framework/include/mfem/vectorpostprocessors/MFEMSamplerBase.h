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

#include "MFEMVectorPostprocessor.h"

/**
 * Abstract base class for sampling MFEM quantities at points.
 *
 * Handles GSLIB point finding and coordinate output independently of the
 * quantity being sampled. Derived classes evaluate and output their quantity.
 */
class MFEMSamplerBase : public MFEMVectorPostprocessor
{
public:
  static InputParameters validParams();

  /// Checks that all query points were found and prepares coordinate output.
  void initialSetup() override;

  /// Locates the query points again if the mesh has changed since they were last located.
  void initialize() override;

  /// Copies interpolated values into the VPP vectors.
  void finalize() override = 0;

protected:
  /** Classification returned by GSLIB for a query point's location. */
  enum class PointLocationCode : unsigned int
  {
    INTERNAL = 0,
    BORDER = 1,
    NOT_FOUND = 2,
  };

  MFEMSamplerBase(const InputParameters & parameters,
                  const std::vector<Point> & points,
                  mfem::ParMesh & mesh);

  /// Original query points used for point-location diagnostics.
  const std::vector<Point> _query_points;
  /// MFEM mesh on which the sampled quantity is defined.
  mfem::ParMesh & _mesh;
  /// GSLIB point finder used to locate and interpolate the query points.
  mfem::FindPointsGSLIB _finder;
  /// MFEM vector containing the query-point coordinates.
  mfem::Vector _points;
  /// Mesh update counter when the query points were last located.
  long _mesh_sequence;
  /// Declared VPP output vectors for spatial coordinates ("x_0", "x_1", ...).
  std::vector<std::reference_wrapper<VectorPostprocessorValue>> _declared_points;
};

#endif // MOOSE_MFEM_ENABLED
