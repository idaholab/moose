//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "InitialCondition.h"

class QuadSubChannelMesh;

/**
 * An abstract class for ICs for quadrilateral subchannels
 */
class QuadSubChannelBaseIC : public InitialCondition
{
public:
  QuadSubChannelBaseIC(const InputParameters & params);

protected:
  /**
   * Check that `mesh` is QuadSubChannelMesh and if not, report an error.
   */
  const QuadSubChannelMesh & getMesh(const MooseMesh & mesh) const;

  const QuadSubChannelMesh & _mesh;

  /**
   * The assembly of the element being initialized: its "assembly_id" in an SCM core, or 0 for a
   * single assembly
   */
  unsigned int assembly() const;

private:
  /// Index of the "assembly_id" extra element integer, if the mesh has one
  const unsigned int _assembly_id_index;

public:
  static InputParameters validParams();
};
