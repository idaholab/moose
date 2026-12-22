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
#include "TriSubChannelMesh.h"
#include "SubChannelEnums.h"

/**
 * Mesh generator that builds a mesh of 1D lines representing subchannels and pins in a triangular
 * assembly.
 */
class SCMTriAssemblyMeshGenerator : public MeshGenerator
{
public:
  SCMTriAssemblyMeshGenerator(const InputParameters & parameters);

  std::unique_ptr<MeshBase> generate() override;

  /// Connectivity and geometry of the assembly, as computed from the parameters
  const TriAssemblyData & data() const { return _data; }

protected:
  /// Connectivity and geometry of the assembly, computed from the parameters
  TriAssemblyData _data;

  /// Build the 1D pin elements and append them to the subchannel mesh.
  void buildPinMesh(MeshBase & mesh_base);

  /// subchannel block index
  const unsigned int _subchannel_block_id;
  /// pin block index
  const unsigned int _pin_block_id;
  /// form loss coefficient of subchannels affected by blockage
  const std::vector<Real> _k_blockage;

public:
  static InputParameters validParams();
};
