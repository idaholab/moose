//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#pragma once

#include "DiscreteSymmetry.h"
#include "InputParameters.h"

/**
 Interface for MFEM mesh objects providing methods querying topological information about an
 mfem::Mesh
 */
class MFEMTopology
{
public:
  static InputParameters validParams();

  MFEMTopology(const InputParameters & parameters);

  /**
   * Return the map between pairs of topologically equivalent vertices in the mesh,
   * each replicated vertex @a i is paired with a primary vertex @a vertex_map[i].
   * Largely copies mfem::Mesh::CreatePeriodicVertexMapping but supports a broader class of
   * symmetry maps between equivalent vertices.
   */
  std::vector<int> CreateTopologicallyEquivalentVertexMap(const mfem::Mesh & mfem_mesh) const;

  /**
   * Declare a translational symmetry via a translation vector between pairs of equivalent vertices
   */
  void DeclareTranslationalSymmetry(const mfem::Vector & translation);

  /**
   * Declare a rotational symmetry via the order of rotational symmetry about a specified axis
   */
  void DeclareRotationalSymmetry(const unsigned int rotational_symmetry_order,
                                 const mfem::Vector & rotation_axis);

  /**
   * Return whether the mesh has periodicity applited
   */
  bool isPeriodic() const { return _periodic; }

  /**
   * Return whether any rotational symmetry has been declared for the mesh
   */
  bool hasRotationalSymmetry() const { return _rotationally_periodic; }

private:
  /**
   * Error out because the symmetry transform with index @a transform_id pairs no boundary
   * vertices, naming the input parameter that declared it where there is one
   */
  [[noreturn]] void ReportUnpairedSymmetry(const std::size_t transform_id) const;

  /// Parameters of the mesh object, used to attribute errors to its symmetry parameters
  const InputParameters & _topology_params;
  // Stores whether any periodicity has been applied to the mesh
  bool _periodic{false};
  /// Whether any rotational symmetry has been declared for the mesh
  bool _rotationally_periodic{false};
  // Vector of translation vectors that pair periodically equivalent vertices
  std::vector<mfem::Vector> _lattice_vectors;
  // Axis of rotational symmetry exhibited by the mesh
  std::vector<mfem::Vector> _rotational_symmetry_axes;
  // Orders of rotational symmetry exhibited by the mesh about each of the rotational symmetry axes
  std::vector<unsigned int> _rotational_symmetry_orders;
  // Container to store set of discrete symmetries added to this object
  std::vector<std::shared_ptr<Moose::MFEM::DiscreteSymmetry>> _symmetry_transforms;
  // Maximum distance between two coordinates allowed for points to be considered to be co-incident,
  // relative to the diagonal of the bounding box of the boundary vertices
  const mfem::real_t _coincidence_tolerance;
};

#endif
