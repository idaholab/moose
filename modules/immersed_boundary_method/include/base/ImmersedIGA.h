//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "XFEMInterface.h"
#include "KDTree.h"
#include "ImmersedCutCellQuadrature.h"

#include "libmesh/threads.h"

#include <map>
#include <mutex>

class BoundaryMeshBuilder;
class PointInSurfaceCheckInterface;

/**
 * Finite cell weighting for immersed boundary analysis.
 *
 * The physical domain is the region on one side of a closed surface; the rest of the background
 * mesh is the fictitious domain. On affine Cartesian cells the volume weights of a cut cell
 * are fitted to the polynomial moments of the faceted cut region at the standard Gauss
 * points; the indicator rule samples the domain at those points instead. Face weights
 * always sample it.
 * Operators that compute their own integration measures, including FV face fluxes, bypass
 * these weights.
 */
class ImmersedIGA : public XFEMInterface
{
public:
  static InputParameters validParams();

  ImmersedIGA(const InputParameters & params);

  /// The mesh is never modified, so there is nothing to update
  bool update(Real /*time*/,
              const std::vector<std::shared_ptr<NonlinearSystemBase>> & /*nl*/,
              AuxiliarySystem & /*aux*/) override;

  /// No nodes are ever created, so there is no new solution to initialize
  void initSolution(const std::vector<std::shared_ptr<NonlinearSystemBase>> & /*nl*/,
                    AuxiliarySystem & /*aux*/) override;

  bool getXFEMWeights(MooseArray<Real> & weights,
                      const Elem * elem,
                      libMesh::QBase * qrule,
                      const MooseArray<Point> & q_points) override;

  bool getXFEMFaceWeights(MooseArray<Real> & weights,
                          const Elem * elem,
                          libMesh::QBase * qrule,
                          const MooseArray<Point> & q_points,
                          unsigned int side) override;

  /// No element is ever cut or healed
  bool updateHeal() override { return false; }

  /// Fictitious weight for a surface operator on the same physical domain.
  Real outsideFactor(const PointInSurfaceCheckInterface * classifier, bool inside) const;

  /// Weight contrast at the boundary of this same classifier and physical domain.
  Real interfaceWeightContrast(const PointInSurfaceCheckInterface * classifier, bool inside) const;

  /// Indicator alpha at a point: 1 in the physical domain, the outside factor elsewhere
  Real indicator(const Point & p) const;

  /// Whether a point lies in the physical domain
  bool inPhysicalDomain(const Point & p) const;

private:
  /// Quadrature multipliers for one volume or side, with the physical points used to build them.
  struct CachedWeights
  {
    /// Physical quadrature points the multipliers were computed for
    std::vector<Point> points;
    /// Multipliers of the standard quadrature weights
    std::vector<Real> alpha;
    /// False when every multiplier is one, so the standard rule applies unchanged
    bool any_fictitious;
  };

  /**
   * Fill the multipliers, returning false when the original rule can be used.
   * @param side The element side, or libMesh::invalid_uint for the element volume
   */
  bool computeWeights(MooseArray<Real> & weights,
                      const Elem & elem,
                      unsigned int side,
                      const MooseArray<Point> & q_points,
                      const libMesh::QBase * volume_rule = nullptr);

  /// An uncut cell uses either the ordinary rule or its uniform fictitious scaling.
  void uniformWeights(CachedWeights & entry, bool inside) const;

  /// Warn if a cut cell rule has fewer than 2p+1 Gauss points per direction for the highest
  /// variable order p
  void checkGaussPoints(std::size_t n) const;

  /// Fit weighted polygon moments at the existing Gauss points of a Cartesian element.
  void polygonWeights(CachedWeights & entry, const Elem & elem, const libMesh::QBase & rule);

  /// Fit polyhedron moments at the existing Gauss points of a Cartesian hexahedron.
  void polyhedronWeights(CachedWeights & entry, const Elem & elem, const libMesh::QBase & rule);
  /// Builds the oriented triangle set once, on the first 3D cut cell
  std::once_flag _polyhedron_setup;
  /// Warns once per object about too few Gauss points on cut cells
  mutable std::once_flag _gauss_warning;
  /// Surface triangles oriented out of the solid that the surface encloses
  std::vector<ImmersedPolygonQuadrature::Triangle> _triangles;
  /// Centers of the xy bounding boxes of the triangles. KDTree's point adaptor references this
  /// vector throughout the search tree's lifetime.
  std::vector<Point> _projected_centers;
  /// Search tree over the projected triangle centers
  std::unique_ptr<KDTree> _projected_tree;
  /// Largest radius of a projected triangle box about its center, which pads the searches
  Real _max_projected_radius = 0;
  /// Triangles overlapping each xy column of cells, keyed by the column bounds
  std::map<std::array<Real, 4>, std::vector<ImmersedPolygonQuadrature::Triangle>> _xy_columns;

  /// The classifier's own boundary mesh. Null for the ordinary indicator rule.
  const BoundaryMeshBuilder * _polygon_builder = nullptr;
  /// Collects and validates the polygon edges once, on the first 2D cut cell
  std::once_flag _polygon_setup;
  /// Edges of the closed polygon loops
  std::vector<ImmersedPolygonQuadrature::Segment> _segments;
  /// Edges overlapping each x column of cells. A vertical parity ray needs all edges
  /// overlapping the column, including edges outside the cell.
  std::map<std::pair<Real, Real>, std::vector<ImmersedPolygonQuadrature::Segment>> _columns;

  /// Alpha is cached per (element id, side), because classifying a point against the surface
  /// costs far more than assembling at it and does not change for a static body
  std::map<std::pair<dof_id_type, unsigned int>, CachedWeights> _cache;

  /// Guards _cache, which assembly threads share
  libMesh::Threads::spin_mutex _cache_mutex;

  /// Classifier resolved after add_user_object and shared read only during assembly
  const PointInSurfaceCheckInterface * const _in_out_test;

  /// Whether the physical domain is the inside of the immersed surface
  const bool _domain_is_inside;

  /// Weight multiplier applied in the fictitious domain
  const Real _outside_factor;
};

inline bool
ImmersedIGA::update(Real /*time*/,
                    const std::vector<std::shared_ptr<NonlinearSystemBase>> & /*nl*/,
                    AuxiliarySystem & /*aux*/)
{
  return false;
}

inline void
ImmersedIGA::initSolution(const std::vector<std::shared_ptr<NonlinearSystemBase>> & /*nl*/,
                          AuxiliarySystem & /*aux*/)
{
}

inline Real
ImmersedIGA::outsideFactor(const PointInSurfaceCheckInterface * classifier, bool inside) const
{
  if (classifier != _in_out_test || inside != _domain_is_inside)
    mooseError("Interface terms require matching volume and surface classifiers and "
               "physical domains.");
  return _outside_factor;
}

inline Real
ImmersedIGA::interfaceWeightContrast(const PointInSurfaceCheckInterface * classifier,
                                     bool inside) const
{
  return 1 - outsideFactor(classifier, inside);
}
