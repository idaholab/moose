//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "GeneralUserObject.h"

#include <unordered_map>

namespace libMesh
{
class QBase;
}

class BoundaryMeshBuilder;
class KDTree;
class PointInSurfaceCheckInterface;

/**
 * Quadrature on an immersed surface mesh, such as an STL triangulation, located in the
 * background mesh.
 *
 * Each surface element receives a Gauss rule. Every quadrature point is assigned to the
 * background element containing it, with a weight equal to the Gauss weight times the surface
 * Jacobian and coordinate factor, and with the unit normal pointing out of the physical domain.
 * Kernels acting on the immersed surface iterate over these points element by element.
 */
class ImmersedSurfaceQuadrature : public GeneralUserObject
{
public:
  static InputParameters validParams();

  ImmersedSurfaceQuadrature(const InputParameters & parameters);

  void meshChanged() override;
  void initialize() override {}
  void execute() override {}
  void finalize() override {}

  /// One quadrature point on the immersed surface
  struct SurfacePoint
  {
    /// Location of the point
    Point point;
    /// Gauss weight times the surface Jacobian and coordinate factor
    Real weight;
    /// Unit normal pointing out of the physical domain
    RealVectorValue normal;
  };

  /// Quadrature points of the immersed surface, grouped by the background element containing them
  const std::unordered_map<const Elem *, std::vector<SurfacePoint>> & pointsByElement() const;

  /// Total surface measure in the physical coordinate system
  Real surfaceMeasure() const;

private:
  /// Build the surface quadrature on first use, after the surface mesh and in-out test exist
  void build() const;

  /// Clip the facets at the cell faces and store a Gauss rule on every piece
  void buildPartitioned(const std::set<SubdomainID> & blocks,
                        KDTree & facet_tree,
                        Real max_radius,
                        const std::vector<RealVectorValue> & normals) const;
  /// Add one point to its background element and to the surface measure
  void storePoint(const Elem * elem, SurfacePoint sample) const;

  /// Points and weights of a Gauss rule on a uniform n-fold subdivision of a surface element
  std::vector<std::pair<Point, Real>>
  subdividedQuadrature(const Elem & selem, unsigned int n, const libMesh::QBase & rule) const;

  /// Surface mesh provider
  const BoundaryMeshBuilder & _builder;

  /// Whether the physical domain is the inside of the surface
  const bool _domain_is_inside;

  /// Gauss order on each surface element
  const Order _order;

  /// Relative offset along the normal used to decide which side it points to
  const Real _orientation_offset;

  /// Largest surface subcell size relative to the smallest background element size
  const Real _subdivision_ratio;

  /// Whether facets are clipped at the Cartesian cell faces
  const bool _partition_on_grid;

  /// Quadrature points grouped by background element; built lazily
  mutable std::unordered_map<const Elem *, std::vector<SurfacePoint>> _points;

  /// Total surface measure
  mutable Real _surface_measure = 0;

  /// Whether the quadrature has been built
  mutable bool _built = false;
};
