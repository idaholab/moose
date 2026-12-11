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
#include "MooseApp.h"

/**
 * Base class for mesh generators that place SCM assembly meshes on a core lattice and merge them
 * into one mesh. Each placed assembly keeps its own subdomains and boundaries, renamed with the
 * assembly index, and is tagged with the "assembly_id" extra element integer. Assemblies are not
 * connected to each other. Derived classes define the lattice and the overlap test.
 */
class SCMCoreMeshGeneratorBase : public MeshGenerator
{
public:
  static InputParameters validParams();

  SCMCoreMeshGeneratorBase(const InputParameters & parameters);

  std::unique_ptr<MeshBase> generate() override;

protected:
  /**
   * Read the duct size metadata of every input. Called once before the overlap checks; derived
   * classes store what overlap() needs.
   */
  virtual void readAssemblySizes() = 0;

  /**
   * Whether the ducts of two inputs overlap when their centers are \p offset apart. Ducts that
   * only touch do not overlap.
   */
  virtual bool overlap(unsigned int input_a, unsigned int input_b, const Point & offset) const = 0;

  /**
   * Store the connectivity record of placed assembly \p k in the subchannel mesh, if the core is
   * built for one. The record is a copy of the record of input \p input, centered at \p center,
   * with node tables pointing at the copy's nodes in \p mesh, whose ids are those of the input
   * mesh shifted by \p node_offset.
   */
  virtual void storeAssembly(unsigned int k,
                             unsigned int input,
                             const Point & center,
                             MeshBase & mesh,
                             dof_id_type node_offset) = 0;

  /**
   * Store a copy of the record of the assembly generator behind input \p input (following a duct
   * generator to its input) as assembly \p k of the subchannel mesh. Does nothing if the core is
   * not built for a subchannel mesh. \p DuctT is the duct generator type that wraps an assembly.
   */
  template <typename MeshT, typename AssemblyT, typename DuctT>
  void storeAssemblyRecord(unsigned int k,
                           unsigned int input,
                           const Point & center,
                           MeshBase & mesh,
                           dof_id_type node_offset);

  /// Names of the input SCM 1D assembly, duct, or 3D visualization assembly mesh generators
  const std::vector<MeshGeneratorName> & _input_names;
  /// Input meshes
  const std::vector<std::unique_ptr<MeshBase> *> _meshes;
  /// Core pattern of indices into the inputs; -1 marks an empty position
  const std::vector<std::vector<int>> & _pattern;
  /// Center-to-center distance between neighboring assembly positions [m]
  const Real _assembly_pitch;
  /// Placed assemblies in pattern order: (index into the inputs, x-y center of the assembly)
  std::vector<std::pair<unsigned int, Point>> _assemblies;

  /**
   * Check that a pattern entry is -1 or a valid input index and, if it is an index, place that
   * input at \p center.
   */
  void addAssembly(int entry, const Point & center);
};

template <typename MeshT, typename AssemblyT, typename DuctT>
void
SCMCoreMeshGeneratorBase::storeAssemblyRecord(const unsigned int k,
                                              const unsigned int input,
                                              const Point & center,
                                              MeshBase & mesh,
                                              const dof_id_type node_offset)
{
  auto * const sch_mesh = dynamic_cast<MeshT *>(_mesh);
  if (!sch_mesh)
    return;

  const MeshGenerator * gen = &_app.getMeshGenerator(_input_names[input]);
  // The duct generator names the duct subdomain after itself, and the core appends "_k"
  std::vector<Node *> duct_nodes;
  if (dynamic_cast<const DuctT *>(gen))
  {
    const auto duct_id = mesh.get_id_by_name(gen->name() + "_" + std::to_string(k));
    std::set<dof_id_type> node_ids;
    for (const auto * const elem : mesh.element_ptr_range())
      if (elem->subdomain_id() == duct_id)
        for (const auto & node : elem->node_ref_range())
          node_ids.insert(node.id());
    for (const auto id : node_ids)
      duct_nodes.push_back(mesh.node_ptr(id));
    gen = &_app.getMeshGenerator(gen->template getParam<MeshGeneratorName>("input"));
  }
  const auto * const assembly_gen = dynamic_cast<const AssemblyT *>(gen);
  if (!assembly_gen)
    paramError("inputs", "Input '", _input_names[input], "' is not an SCM assembly or duct mesh.");

  auto data = assembly_gen->data();
  data.center = center;
  // The record's nodes belong to the input mesh; its copy in the core has the same node ids shifted
  // by node_offset
  const auto remap = [&mesh, node_offset](std::vector<std::vector<Node *>> & table)
  {
    for (auto & column : table)
      for (auto & node : column)
        node = mesh.node_ptr(node->id() + node_offset);
  };
  for (auto * const table : data.nodeTables())
    remap(*table);
  sch_mesh->setAssembly(k, data);
  if (!duct_nodes.empty())
    sch_mesh->setChannelToDuctMaps(duct_nodes, k);
  // The assembly generator computes these on the mesh record, not on the record it hands out
  sch_mesh->computeGapCenterDistances(k);
  sch_mesh->computeAssemblyHydraulicParameters(k);
}
