//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "BlockWeightedPartitioner.h"
#include "MooseMeshUtils.h"
#include "MooseApp.h"

#include "libmesh/elem.h"

#include <algorithm>
#include <map>

registerMooseObject("MooseApp", BlockWeightedPartitioner);

InputParameters
BlockWeightedPartitioner::validParams()
{
  InputParameters params = PetscExternalPartitioner::validParams();

  params.addRequiredParam<std::vector<SubdomainName>>(
      "block", "The list of block ids (SubdomainID) that this object will be applied");

  params.addRequiredParam<std::vector<dof_id_type>>(
      "weight", "The list of weights (integer) that specify how heavy each block is");

  params.set<bool>("apply_element_weight") = true;

  params.addClassDescription("Partition mesh by weighting blocks");

  return params;
}

BlockWeightedPartitioner::BlockWeightedPartitioner(const InputParameters & params)
  : PetscExternalPartitioner(params),
    _blocks(getParam<std::vector<SubdomainName>>("block")),
    _weights(getParam<std::vector<dof_id_type>>("weight"))
{
  // ANY_BLOCK_ID stands for all blocks, so it cannot be paired with weights of single blocks. One
  // weight on all blocks gives the same partition as no weights.
  if (std::find(_blocks.begin(), _blocks.end(), "ANY_BLOCK_ID") != _blocks.end())
    paramError(
        "block",
        "ANY_BLOCK_ID is not supported. Use PetscExternalPartitioner for a partition without "
        "block weights.");

  if (_blocks.size() != _weights.size())
    paramError("block",
               "Number of weights ",
               _weights.size(),
               " does not match with the number of blocks ",
               _blocks.size());
}

std::unique_ptr<Partitioner>
BlockWeightedPartitioner::clone() const
{
  return _app.getFactory().clone(*this);
}

void
BlockWeightedPartitioner::initialize(MeshBase & mesh)
{
  // Get the IDs from the supplied names
  const auto block_ids = MooseMeshUtils::getSubdomainIDs(mesh, _blocks);

  // Setup the block -> weight map for use in computeElementWeight. This partitioner is also
  // applied to intermediate meshes of mesh generators, on which a block name may map to another
  // id or not exist yet, so the map is rebuilt for every mesh.
  _blocks_to_weights.clear();
  _blocks_to_weights.reserve(_weights.size());
  for (const auto i : index_range(block_ids))
    _blocks_to_weights[block_ids[i]] = _weights[i];
}

void
BlockWeightedPartitioner::meshPrepared(MeshBase & mesh)
{
  // Make sure all of the blocks exist and each one is listed once, as a block given by both name
  // and id would get only one of its weights
  const auto block_ids = MooseMeshUtils::getSubdomainIDs(mesh, _blocks);
  std::set<subdomain_id_type> mesh_block_ids;
  mesh.subdomain_ids(mesh_block_ids);
  std::map<subdomain_id_type, SubdomainName> listed_blocks;
  for (const auto i : index_range(block_ids))
  {
    if (!mesh_block_ids.count(block_ids[i]))
      paramError("block", "The block ", _blocks[i], " was not found on the mesh");
    const auto [it, inserted] = listed_blocks.emplace(block_ids[i], _blocks[i]);
    if (!inserted)
      paramError("block", "The blocks ", it->second, " and ", _blocks[i], " are the same block");
  }

  // The weights are also queried (e.g. by WorkBalance) when the final mesh was not partitioned
  initialize(mesh);
}

dof_id_type
BlockWeightedPartitioner::computeElementWeight(Elem & elem) const
{
  // Blocks that are not listed keep the default weight
  const auto it = _blocks_to_weights.find(elem.subdomain_id());
  return it != _blocks_to_weights.end() ? it->second : 1;
}
