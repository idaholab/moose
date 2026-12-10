//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

// MOOSE includes
#include "MooseObject.h"
#include "Restartable.h"

#include "libmesh/partitioner.h"

/**
 * Base class for MOOSE partitioner
 */
class MoosePartitioner : public libMesh::Partitioner, public MooseObject, public Restartable
{
public:
  static InputParameters validParams();

  MoosePartitioner(const InputParameters & params);

  /**
   * Whether the partition depends on the subdomain ids of the elements. Mesh generators partition
   * their intermediate meshes, whose subdomain ids can still change, so the final mesh from the
   * generators is partitioned again when this is true.
   */
  virtual bool dependsOnSubdomains() const { return false; }

  /**
   * Called once with the final, prepared mesh, whether or not it was partitioned (it is not in
   * serial, on recover or with skip_partitioning). Checks the partitioner parameters against that
   * mesh and sets up any data that depends on it. Intermediate meshes from mesh generators need not
   * contain every subdomain yet, so subdomain checks belong here rather than in the partitioning.
   */
  virtual void meshPrepared(MeshBase & /*mesh*/) {}
};
