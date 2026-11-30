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

/**
 * This class deletes elements from the mesh data structure
 * after it has been generated or read but before any FEM
 * data structures are initialized. Users are free to implement
 * their own derived classes by providing an implementation
 * for "shouldDelete".
 */
class ElementDeletionGeneratorBase : public MeshGenerator
{
public:
  static InputParameters validParams();

  ElementDeletionGeneratorBase(const InputParameters & parameters);

  std::unique_ptr<MeshBase> generate() override;

protected:
  std::unique_ptr<MeshBase> & _input;

  /**
   * Method that returns a Boolean indicating whether an
   * element should be removed from the mesh.
   */
  virtual bool shouldDelete(const Elem * elem) = 0;

  /**
   * Whether the neighbor pointers of the remaining elements are valid after the deletion, so that
   * they do not have to be found again afterwards.
   *
   * When an element is deleted, the pointer to it in each of its neighbors is set to nullptr. That
   * is the valid state of a side without a neighbor, which is what finding the neighbors again
   * would also give, so deleting a neighbor does not make the neighbor pointers invalid.
   *
   * This is not the case, and false is returned, when:
   * - the mesh is distributed, as the neighbors of the deleted elements may be remote elements
   *   and the partitioning has to be done again
   * - the mesh has disjoint neighbor boundary pairs, whose neighbors are only set when finding
   *   the neighbors
   */
  bool neighborsStayValid(const MeshBase & mesh) const;

  ///  Assign a boundary name to the cut surface?
  const bool _assign_boundary;

  ///  Delete elements whose interior parents are slated for deletion?
  const bool _delete_exteriors;

  /// Name of the boundary name to assign to the cut surface
  const BoundaryName _boundary_name;
};
