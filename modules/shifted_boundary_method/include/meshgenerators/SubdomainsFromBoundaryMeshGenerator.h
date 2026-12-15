//* This file is part of the MOOSE framework
//* https://www.mooseframework.org
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "SBMSubdomainGeneratorBase.h"
#include "libmesh/bounding_box.h"
#include "SurfaceElement.h"
#include "AdaptiveRayContainmentCheck.h"

/**
 * Assigns volume-mesh subdomain IDs from watertight closed boundary regions grouped by subdomain
 * ID in an external boundary mesh, using ray casting accelerated by a k-d tree.
 */
class SubdomainsFromBoundaryMeshGenerator : public SBMSubdomainGeneratorBase
{
public:
  static InputParameters validParams();
  SubdomainsFromBoundaryMeshGenerator(const InputParameters & parameters);

  std::unique_ptr<libMesh::MeshBase> generate() override;

protected:
  /// Cache of bounding box and checker pointers for fast spatial queries
  struct SubdomainCheckerEntry
  {
    /// Subdomain ID associated with this checker
    SubdomainID subdomain_id;
    /// Bounding box enclosing the surface elements of this subdomain
    BoundingBox bbox;
    /// Pointer to the ray-casting containment checker for this subdomain
    AdaptiveRayContainmentCheck * checker;
  };

  /// Reference to the external boundary mesh defining closed boundary regions
  std::unique_ptr<libMesh::MeshBase> & _boundary_mesh;

  /// Owned boundary mesh, kept alive so SurfaceElement pointers outlive wrappers and checkers
  std::unique_ptr<libMesh::MeshBase> _owned_boundary_mesh;

  /// Centroids of the boundary elements grouped by subdomain ID
  std::unordered_map<SubdomainID, std::vector<Point>> _centroids_by_subdomain;
  /// Boundary-element wrappers grouped by subdomain ID
  std::unordered_map<SubdomainID, std::vector<std::unique_ptr<SurfaceElement>>>
      _boundary_elements_by_subdomain;
  /// Axis-aligned bounding boxes of the boundary elements grouped by subdomain ID
  std::unordered_map<SubdomainID, BoundingBox> _bboxes_by_subdomain;

  /// Point-containment checkers keyed by subdomain ID
  std::unordered_map<SubdomainID, std::unique_ptr<AdaptiveRayContainmentCheck>>
      _checkers_by_subdomain;
  /// Contiguous checker metadata cached for fast per-element candidate scans
  std::vector<SubdomainCheckerEntry> _checker_entries;

  /// Ray shooting direction in Point format
  Point _ray_direction;

  /// Tolerance for ray-surface intersection and surface proximity checks
  Real _eps;
  /// Maximum number of boundary-element centroids per leaf node of the k-d tree
  unsigned int _leaf_max_size;

  /// Group boundary elements, centroids, and bounding boxes by subdomain ID
  void buildSubdomainGroupedData();

  /// Build the point-containment checkers for each subdomain ID
  void buildContainmentCheckers();

  /// @brief Check whether two bounding boxes overlap within a small tolerance.
  static bool
  boundingBoxesIntersect(const BoundingBox & lhs, const BoundingBox & rhs, const Real tolerance);
};
