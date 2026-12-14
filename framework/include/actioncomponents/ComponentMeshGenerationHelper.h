//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ActionComponent.h"
#include "InputParameters.h"
#include "MooseTypes.h"

/**
 * Helper class to add the mesh generators forming a Component's mesh, with options to report
 * and output the intermediate meshes.
 */
class ComponentMeshGenerationHelper : public virtual ActionComponent
{
public:
  static InputParameters validParams();

  ComponentMeshGenerationHelper(const InputParameters & params);

  virtual bool hasMesh() const override { return !_own_mesh_mg_name.empty(); }
  virtual MeshGeneratorName getOwnMeshMeshGeneratorName() const override;

protected:
  /// Set the name of the mesh generator that gives the mesh for this component
  void setOwnMeshMeshGeneratorName(const MeshGeneratorName & mg_name)
  {
    _own_mesh_mg_name = mg_name;
  }

  /**
   * Adds a mesh generator to the MeshGeneratorSystem
   * @param type type of the mesh generator to create
   * @param suffix suffix to append to the name of the component
   * @param params parameters to create the mesh generator with
   * The verbosity parameters will be set in the params (hence the non-const reference)
   */
  void
  addMeshGenerator(const std::string & type, const std::string & suffix, InputParameters & params);

  /// Name of the mesh generator that gives the mesh for just this component. This can differ from
  /// the top-most mesh generator, because the top-most mesh generator could be stitching to another
  MeshGeneratorName _own_mesh_mg_name;

  // protected and not private in case addMeshGenerator is bypassed
  /// Whether to show the current status of the mesh in the console after each mesh generation step
  const bool _show_mesh_generation_info;
  /// Whether to show the output the mesh to exodus after each mesh generation step
  const bool _output_intermediate_meshes;
  /// Whether to introduce a number in the mesh generator name to facilitate sorting
  const bool _number_mesh_generator_output;
};
