//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "MeshGenerator.h"
#include "QuadSubChannelMesh.h"
#include "QuadSubChannelMesh.h"

/**
 * Mesh generator that builds a mesh of 1D lines representing subchannels and pins in a
 * quadrilateral assembly.
 */
class SCMQuadAssemblyMeshGenerator : public MeshGenerator
{
public:
  static InputParameters validParams();

  SCMQuadAssemblyMeshGenerator(const InputParameters & params);

  virtual std::unique_ptr<MeshBase> generate() override;

  /// Connectivity and geometry of the assembly, as computed from the parameters
  const QuadAssemblyData & data() const { return _data; }

protected:
  /// Connectivity and geometry of the assembly, computed from the parameters
  QuadAssemblyData _data;

  /// Build the 1D subchannel elements and inlet/outlet boundaries.
  void buildSubchannelMesh(MeshBase & mesh_base, BoundaryInfo & boundary_info);
  /// Build the 1D pin elements for assemblies with pins.
  void buildPinMesh(MeshBase & mesh_base);
  /// Move generated mesh metadata into the concrete QuadSubChannelMesh object.
  void transferMetadata(QuadSubChannelMesh & sch_mesh);

protected:
  /// form loss coefficient of subchannels affected by blockage
  std::vector<Real> _k_blockage;

  /**
   * The side gap, not to be confused with the gap between pins, this refers to the gap
   * next to the duct or else the distance between the subchannel centroid to the duct wall.
   * distance(edge pin center, duct wall) = pitch / 2 + side_gap [m].
   */

  /// subchannel block index
  unsigned int _subchannel_block_id;
  /// pin block index
  unsigned int _pin_block_id;
};
