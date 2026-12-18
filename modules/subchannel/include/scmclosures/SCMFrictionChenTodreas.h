//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "SCMFrictionClosureBase.h"
#include "TriSubChannelMesh.h"
#include "QuadSubChannelMesh.h"

/**
 * Class that calculates the friction factor using the Chen-Todreas correlations.
 * For triangular wire-wrapped lattices, the user may select either the Upgraded
 * Chen-Todreas or Pacio-Chen-Todreas parameterization. It is used for both quad and tri lattices.
 */
class SCMFrictionChenTodreas : public SCMFrictionClosureBase
{
public:
  static InputParameters validParams();

  SCMFrictionChenTodreas(const InputParameters & parameters);

  virtual Real computeFrictionFactor(const FrictionStruct & friction_info) const override;

protected:
  Real computeTriLatticeFrictionFactor(const FrictionStruct & friction_info) const;
  Real computeQuadLatticeFrictionFactor(const FrictionStruct & friction_info) const;
  /// Whether an assembly is a triangular assembly with wire-wrap geometry
  bool hasWireWrap(unsigned int assembly) const;

  /// Keep track of the lattice type
  bool _is_tri_lattice;
  /// Pointer to the tri lattice mesh
  const TriSubChannelMesh * const _tri_sch_mesh;
  /// Pointer to the quad lattice mesh
  const QuadSubChannelMesh * const _quad_sch_mesh;
  /// Chen-Todreas correlation version
  const MooseEnum & _friction_model;
};
