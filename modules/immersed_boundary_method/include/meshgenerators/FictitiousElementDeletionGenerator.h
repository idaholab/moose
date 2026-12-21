//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ElementDeletionGeneratorBase.h"

#include <unordered_set>

/**
 * Deletes the elements of a background mesh that lie entirely in the fictitious domain of an
 * immersed closed surface, keeping every element in the physical domain or cut by the surface.
 *
 * By default, overlapping facet boxes identify potential cuts. On affine Cartesian cells an
 * optional facet intersection test removes bounding box false positives and preserves contacts.
 * The vertex average decides the side of each remaining element.
 *
 * Unused spline control point NodeElems are removed. A volume element that an imported
 * extraction matrix uses as a master for a retained row is also retained.
 */
class FictitiousElementDeletionGenerator : public ElementDeletionGeneratorBase
{
public:
  static InputParameters validParams();

  FictitiousElementDeletionGenerator(const InputParameters & parameters);

  std::unique_ptr<MeshBase> generate() override;

protected:
  bool shouldDelete(const Elem * elem) override;

private:
  /// Fill _deleted_ids from the background mesh, and drop the constraint rows of the nodes that
  /// the deletion leaves without an element
  void markDeletions(MeshBase & mesh);

  /// The immersed surface mesh
  std::unique_ptr<MeshBase> & _surface;

  /// Whether the physical domain is the inside of the immersed surface
  const bool _domain_is_inside;

  /// Ids of the elements to delete
  std::unordered_set<dof_id_type> _deleted_ids;
};
