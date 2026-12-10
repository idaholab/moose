//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "MoosePartitioner.h"

/**
 * Assigns all elements of each assembly of an SCM core to one rank, balancing the element counts
 * over the ranks. A mesh without the 'assembly_id' extra element integer of the core mesh
 * generators is a single assembly and goes to rank 0.
 */
class SCMAssemblyPartitioner : public MoosePartitioner
{
public:
  static InputParameters validParams();

  SCMAssemblyPartitioner(const InputParameters & params);

  virtual std::unique_ptr<Partitioner> clone() const override;

protected:
  virtual void _do_partition(MeshBase & mesh, const unsigned int n) override;
};
