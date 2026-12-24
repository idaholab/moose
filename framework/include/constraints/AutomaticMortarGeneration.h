//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "MortarSegmentInfo.h"
#include "Mortar3DSubpatchPlane.h"
#include "MooseHashing.h"
#include "ConsoleStreamInterface.h"
#include "MooseError.h"
#include "MooseUtils.h"

// libMesh includes
#include "libmesh/id_types.h"
#include "libmesh/equation_systems.h"
#include "libmesh/elem.h"
#include "libmesh/int_range.h"
#include "libmesh/vector_value.h"

#include "metaphysicl/raw_type.h"

// C++ includes
#include <array>
#include <cmath>
#include <functional>
#include <optional>
#include <set>
#include <memory>
#include <vector>
#include <unordered_map>

// Forward declarations
class GetPot;

// Using statements
using libMesh::CompareDofObjectsByID;

typedef boundary_id_type BoundaryID;
typedef subdomain_id_type SubdomainID;

namespace Moose
{
namespace Mortar
{
/**
 * Construct the two tangent vectors used by mortar from a unit normal. The template keeps the
 * Real-valued and AD contact geometry on the same Householder chart and therefore gives them
 * identical values.
 *
 * The returned vectors are the reflections of two Cartesian basis vectors, so together with the
 * normal they form an orthonormal frame everywhere, including the singular pole of the primary
 * chart. Callers may use them directly and must not renormalize.
 * See Lopes, Silva, and Ambrosio, Computer-Aided Design 45(3), 2013, pp. 683-694.
 */
template <typename Vector>
std::array<Vector, 2>
householderTangents(const Vector & normal)
{
  mooseAssert(MooseUtils::absoluteFuzzyEqual(MetaPhysicL::raw_value(normal.norm()), 1),
              "The input nodal normal should have unity norm");

  const Vector h_vector(normal(0) + 1.0, normal(1), normal(2));

  // The h = n + e_x chart is singular at (-1, 0, 0), where the complementary h2 = n - e_x chart
  // is regular. The h2 frame has determinant -1, so negating its second tangent gives the same
  // positive orientation as the primary chart. At the pole, the frame is
  // {(0, 1, 0), (0, 0, -1)} with nonzero derivatives.
  if (std::abs(MetaPhysicL::raw_value(h_vector(0))) < TOLERANCE)
  {
    const Vector h2_vector(normal(0) - 1.0, normal(1), normal(2));
    const auto h2_squared = h2_vector.norm_sq();
    return {{Vector(-2.0 * h2_vector(0) * h2_vector(1) / h2_squared,
                    1.0 - 2.0 * h2_vector(1) * h2_vector(1) / h2_squared,
                    -2.0 * h2_vector(1) * h2_vector(2) / h2_squared),
             Vector(2.0 * h2_vector(0) * h2_vector(2) / h2_squared,
                    2.0 * h2_vector(1) * h2_vector(2) / h2_squared,
                    2.0 * h2_vector(2) * h2_vector(2) / h2_squared - 1.0)}};
  }

  // The squared norm avoids propagating derivatives through a square root.
  const auto h_squared = h_vector.norm_sq();
  return {{Vector(-2.0 * h_vector(0) * h_vector(1) / h_squared,
                  1.0 - 2.0 * h_vector(1) * h_vector(1) / h_squared,
                  -2.0 * h_vector(1) * h_vector(2) / h_squared),
           Vector(-2.0 * h_vector(0) * h_vector(2) / h_squared,
                  -2.0 * h_vector(1) * h_vector(2) / h_squared,
                  1.0 - 2.0 * h_vector(2) * h_vector(2) / h_squared)}};
}

/**
 * Construct the two tangent vectors used by mortar from a unit normal on a \p dim dimensional
 * mesh.
 *
 * In 2D the first tangent is e_z x n and the second is e_z, as in Gitterle, Popp, Gee, and Wall,
 * Int. J. Numer. Meth. Engng. 84(5), 2010, pp. 543-571, eq. (37). This frame is smooth for every
 * in-plane normal, whereas householderTangents() switches charts near n = (-1, 0, 0) and flips the
 * sign of both tangents there. Away from that pole the two constructions coincide. Tangential
 * Lagrange multipliers are stored in this frame, so a sign flip would reverse their meaning during
 * a nonlinear solve. In 3D every frame built from the normal alone has a discontinuity somewhere,
 * and householderTangents() is used.
 */
template <typename Vector>
std::array<Vector, 2>
nodalTangents(const Vector & normal, const unsigned int dim)
{
  if (dim == 2)
    return {{Vector(-normal(1), normal(0), 0.0), Vector(0.0, 0.0, 1.0)}};

  return householderTangents(normal);
}
}
}

/**
 * Parent-face reference coordinates associated with the vertices of one triangular mortar segment.
 */
struct MortarSegmentReferencePoints
{
  std::array<Point, 3> secondary_reference_points;
  std::array<Point, 3> primary_reference_points;
};

/**
 * This class is a container/interface for the objects involved in
 * automatic generation of mortar spaces.
 */
class AutomaticMortarGeneration : public ConsoleStreamInterface
{
public:
  /**
   * The name of the nodal normals system. We store this in one place
   * so it's easy to change later.
   */
  const static std::string system_name;

  /**
   * Must be constructed with a reference to the Mesh we are
   * generating mortar spaces for.
   */
  AutomaticMortarGeneration(MooseApp & app,
                            MeshBase & mesh_in,
                            const std::pair<BoundaryID, BoundaryID> & boundary_key,
                            const std::pair<SubdomainID, SubdomainID> & subdomain_key,
                            bool on_displaced,
                            bool periodic,
                            const bool debug,
                            const bool correct_edge_dropping,
                            const Real minimum_projection_angle,
                            const Mortar3DSubpatchPlane mortar_3d_subpatch_plane,
                            const MortarSegmentTriangulationMode triangulation_mode,
                            const bool triangulate_triangles,
                            const Mortar3DQuadraturePointMapping mortar_3d_qp_mapping =
                                Mortar3DQuadraturePointMapping::NORMAL_PROJECTION,
                            const bool segment_geometry_derivatives = false);

  /**
   * Once the secondary_requested_boundary_ids and
   * primary_requested_boundary_ids containers have been filled in,
   * call this function to build node-to-Elem maps for the
   * lower-dimensional elements.
   */
  void buildNodeToElemMaps();

  /**
   * Computes and stores the nodal normal/tangent vectors in a local data
   * structure instead of using the ExplicitSystem/NumericVector
   * approach. This design was triggered by the way that the
   * GhostingFunctor operates, but I think it is a better/more
   * efficient way to do it anyway.
   */
  void computeNodalGeometry();

  /**
   * Project secondary nodes (find xi^(2) values) to the closest points on
   * the primary surface.
   * Inputs:
   * - The nodal normals values
   * - mesh
   * - nodes_to_primary_elem_map
   *
   * Outputs:
   * - secondary_node_and_elem_to_xi2_primary_elem
   *
   * Defined in the file project_secondary_nodes.C.
   */
  void projectSecondaryNodes();

  /**
   * (Inverse) project primary nodes to the points on the secondary surface
   * where they would have come from (find (xi^(1) values)).
   *
   * Inputs:
   * - The nodal normals values
   * - mesh
   * - nodes_to_secondary_elem_map
   *
   * Outputs:
   * - primary_node_and_elem_to_xi1_secondary_elem
   *
   * Defined in the file project_primary_nodes.C.
   */
  void projectPrimaryNodes();

  /**
   * Builds the mortar segment mesh once the secondary and primary node
   * projections have been completed.
   *
   * Inputs:
   * - mesh
   * - primary_node_and_elem_to_xi1_secondary_elem
   * - secondary_node_and_elem_to_xi2_primary_elem
   * - nodes_to_primary_elem_map
   *
   * Outputs:
   * - mortar_segment_mesh
   * - msm_elem_to_info
   *
   * Defined in the file build_mortar_segment_mesh.C.
   */
  void buildMortarSegmentMesh();

  /**
   * Builds the mortar segment mesh once the secondary and primary node
   * projections have been completed.
   *
   * Inputs:
   * - mesh
   *
   * Outputs:
   * - mortar_segment_mesh
   * - msm_elem_to_info
   */
  void buildMortarSegmentMesh3d();

  /**
   * Statistics for one primary-secondary subdomain pair.
   * Secondary/primary lower-d stats reflect local data (all data for replicated meshes).
   */
  struct MsmSubdomainStats
  {
    SubdomainID primary_subd_id;
    SubdomainID secondary_subd_id;
    std::size_t secondary_lower_n_elems;
    Real secondary_lower_max_volume;
    Real secondary_lower_min_volume;
    Real secondary_lower_median_volume;
    std::size_t primary_lower_n_elems;
    Real primary_lower_max_volume;
    Real primary_lower_min_volume;
    Real primary_lower_median_volume;
    std::size_t msm_n_elems;
    Real msm_max_volume;
    Real msm_min_volume;
    Real msm_median_volume;
  };

  /**
   * Computes mortar segment mesh statistics and returns one entry per subdomain pair.
   * Must be called collectively on all ranks.
   */
  std::vector<MsmSubdomainStats> computeMsmStatistics();

  /**
   * Prints mortar segment mesh statistics to console (calls computeMsmStatistics internally)
   */
  void msmStatistics();

  /**
   * Clears the mortar segment mesh and accompanying data structures
   */
  void clear();

  /**
   * Invalidates the cached MSM node/element ID starting offset so that the next call to
   * buildMortarSegmentMesh3d() recomputes it via allgather. Call this when mesh topology changes.
   */
  void meshChanged() { _msm_node_id_start = std::nullopt; }

  /**
   * returns whether this object is on the displaced mesh
   */
  bool onDisplaced() const { return _on_displaced; }

  /**
   * @return The nodal normals associated with the provided \p secondary_elem
   */
  std::vector<Point> getNodalNormals(const Elem & secondary_elem) const;

  /**
   * @return The nodal normal at \p secondary_node, a node of a secondary lower-dimensional element
   */
  const Point & getNodalNormal(const Node & secondary_node) const;

  /**
   * Compute the two nodal tangents, which are built on-the-fly.
   * @return The nodal tangents associated with the provided \p secondary_elem
   */
  std::array<MooseUtils::SemidynamicVector<Point, 9>, 2>
  getNodalTangents(const Elem & secondary_elem) const;

  /**
   * Build the normalized JxW-weighted secondary nodal normals from AD nodal coordinates.
   *
   * The coordinate functor returns the current coordinates of a node, given by a face and its local
   * index on that face, with their displacement derivatives, so the stored normal values and their
   * derivatives use the same geometry state.
   */
  void
  computeADNodalNormals(const std::function<ADPoint(const Elem &, unsigned int)> & coordinate,
                        std::unordered_map<const Node *, ADRealVectorValue> & nodal_normals) const;

  /**
   * Compute the displacement derivatives of the geometry of one mortar segment. In 2D the segment
   * end points are projections of secondary and primary nodes, so their reference coordinates
   * depend on the node positions and the nodal normals. In 3D the segment nodes are secondary and
   * primary nodes, intersections of their edges, or polygon centers in the secondary subpatch
   * plane, and the quadrature points are projected onto the face subpatches. One
   * implicit-function-theorem step on each projection equation gives these derivatives without
   * changing the Real geometry.
   * @param msm_elem The mortar segment element
   * @param coordinate Functor returning the position of a node, given by a face and its local index
   * on that face, with its displacement derivatives
   * @param nodal_normals The secondary nodal normals with their displacement derivatives, as
   * built by computeADNodalNormals()
   * @param qrule_msm The quadrature rule on the mortar segment
   * @param secondary_xi The reference coordinates of the quadrature points on the secondary face
   * @param primary_xi The reference coordinates of the quadrature points on the primary face
   * @param ad_secondary_xi \p secondary_xi with their displacement derivatives
   * @param ad_primary_xi \p primary_xi with their displacement derivatives
   * @param msm_nodes The positions of the mortar segment nodes with their derivatives
   */
  void mortarSegmentGeometryDerivatives(
      const Elem & msm_elem,
      const std::function<ADPoint(const Elem &, unsigned int)> & coordinate,
      const std::unordered_map<const Node *, ADRealVectorValue> & nodal_normals,
      const libMesh::QBase & qrule_msm,
      const std::vector<Point> & secondary_xi,
      const std::vector<Point> & primary_xi,
      std::vector<ADPoint> & ad_secondary_xi,
      std::vector<ADPoint> & ad_primary_xi,
      std::vector<ADPoint> & msm_nodes) const;

  /**
   * Compute on-the-fly mapping from secondary interior parent nodes to lower dimensional nodes
   * @return The map from secondary interior parent nodes to lower dimensional nodes
   */
  std::map<unsigned int, unsigned int>
  getSecondaryIpToLowerElementMap(const Elem & lower_secondary_elem) const;

  /**
   * Compute on-the-fly mapping from primary interior parent nodes to its corresponding lower
   * dimensional nodes
   * @return The map from primary interior parent nodes to its corresponding lower dimensional
   * nodes
   */
  std::map<unsigned int, unsigned int>
  getPrimaryIpToLowerElementMap(const Elem & primary_elem,
                                const Elem & primary_elem_ip,
                                const Elem & lower_secondary_elem) const;

  /**
   * @return The interior parent of a lower-dimensional primary element, or the element itself if
   * it has no interior parent, e.g. when the primary side is a rigid surface mesh
   */
  static const Elem & primaryInteriorParentOrSelf(const Elem & lower_primary_elem);

  /**
   * Compute the normals at given reference points on a secondary element
   * @param secondary_elem The secondary element used to query for associated nodal normals
   * @param xi1_pts The reference points on the secondary element to evaluate the normals at. The
   * points should only be non-zero in the zeroth entry  because right now our mortar mesh elements
   * are always 1D
   * @return The normals
   */
  std::vector<Point> getNormals(const Elem & secondary_elem,
                                const std::vector<Point> & xi1_pts) const;

  /**
   * Compute the normals at given reference points on a secondary element
   * @param secondary_elem The secondary element used to query for associated nodal normals
   * @param 1d_xi1_pts The reference points on the secondary element to evaluate the normals at. The
   * "points" are single reals corresponding to xi because right now our mortar mesh elements are
   * always 1D
   * @return The normals
   */
  std::vector<Point> getNormals(const Elem & secondary_elem,
                                const std::vector<Real> & oned_xi1_pts) const;

  /**
   * Return lower dimensional secondary element given its interior parent. Helpful outside the
   * mortar generation to locate mortar-related quantities.
   * @param secondary_elem_id The secondary interior parent element id used to query for associated
   * lower dimensional element
   * @return The corresponding lower dimensional secondary element
   */
  const Elem * getSecondaryLowerdElemFromSecondaryElem(dof_id_type secondary_elem_id) const;

  /**
   * Get list of secondary nodes that don't contribute to interaction with any primary element.
   * Used to enforce zero values on inactive DoFs of nodal variables.
   */
  void computeInactiveLMNodes();

  /**
   * Computes inactive secondary nodes when incorrect edge dropping behavior is enabled
   * (any node touching a partially or fully dropped element is dropped)
   */
  void computeIncorrectEdgeDroppingInactiveLMNodes();

  /**
   * Get list of secondary elems without any corresponding primary elements.
   * Used to enforce zero values on inactive DoFs of elemental variables.
   */
  void computeInactiveLMElems();

  /**
   * @return The mortar interface coupling
   */
  const std::unordered_map<dof_id_type, std::unordered_set<dof_id_type>> &
  mortarInterfaceCoupling() const
  {
    return _mortar_interface_coupling;
  }

  /**
   * Request that every process receive the mortar interface couplings of the nonlocal secondary
   * lower-dimensional elements that point-neighbor ghosting reads for its local elements: the
   * point neighbors of its local secondary elements and of the secondary elements coupled to its
   * local elements. Consumers that apply a node's constraint on every process contributing to it,
   * rather than only on the node's owner, need these couplings to preallocate the rows of their
   * local elements.
   */
  void requestNonlocalSecondaryCouplings() { _nonlocal_secondary_couplings = true; }

  /**
   * @return The primary-secondary boundary ID pair
   */
  const std::pair<BoundaryID, BoundaryID> & primarySecondaryBoundaryIDPair() const;

  /**
   * @return The mortar segment mesh
   */
  const MeshBase & mortarSegmentMesh() const { return *_mortar_segment_mesh; }

  /**
   * @return The mortar segment element to corresponding information
   */
  const std::unordered_map<const Elem *, MortarSegmentInfo> & mortarSegmentMeshElemToInfo() const
  {
    return _msm_elem_to_info;
  }

  int dim() const { return _mesh.mesh_dimension(); }

  /// Return the 3D mortar quadrature-point mapping method.
  Mortar3DQuadraturePointMapping mortar3DQpMapping() const { return _mortar_3d_qp_mapping; }

  /// Whether AD includes the displacement dependence of the mortar segment geometry
  bool segmentGeometryDerivatives() const { return _segment_geometry_derivatives; }

  /// Return the parent-face reference coordinates for a mortar segment.
  const MortarSegmentReferencePoints &
  mortarSegmentReferencePoints(const Elem & mortar_segment_elem) const;

  /**
   * @return The set of nodes on which mortar constraints are not active
   */
  const std::unordered_set<const Node *> & getInactiveLMNodes() const
  {
    return _inactive_local_lm_nodes;
  }

  /**
   * @return The list of secondary elems on which mortar constraint is not active
   */
  const std::unordered_set<const Elem *> & getInactiveLMElems() const
  {
    return _inactive_local_lm_elems;
  }

  bool incorrectEdgeDropping() const { return !_correct_edge_dropping; }

  using MortarFilterIter =
      std::unordered_map<dof_id_type, std::set<Elem *, CompareDofObjectsByID>>::const_iterator;

  /**
   * @return A vector of iterators that point to the lower dimensional secondary elements and their
   * associated mortar segment elements that would have nonzero values for a Lagrange shape function
   * associated with the provided node. This method may return an empty container if the node is
   * away from the mortar mesh
   */
  std::vector<MortarFilterIter> secondariesToMortarSegments(const Node & node) const;

  /**
   * @return the lower dimensional secondary element ids and their associated mortar segment
   * elements
   */
  const std::unordered_map<dof_id_type, std::set<Elem *, CompareDofObjectsByID>> &
  secondariesToMortarSegments() const
  {
    return _secondary_elems_to_mortar_segments;
  }

  /**
   * @return All the secondary interior parent subdomain IDs associated with the mortar mesh
   */
  const std::set<SubdomainID> & secondaryIPSubIDs() const { return _secondary_ip_sub_ids; }

  /**
   * @return All the subdomain IDs of the primary interior associated with the mortar mesh: those of
   * the primary interior parents, and those of primary elements without an interior parent, which
   * represent their own interior (e.g. a rigid surface)
   */
  const std::set<SubdomainID> & primaryInternalSubIDs() const { return _primary_internal_sub_ids; }

  /**
   * @return Map from node id to secondary lower-d element pointer
   */
  const std::unordered_map<dof_id_type, std::vector<const Elem *>> & nodesToSecondaryElem() const
  {
    return _nodes_to_secondary_elem_map;
  }

  /**
   * initialize mortar-mesh based output
   */
  void initOutput();

private:
  /// The 3D part of mortarSegmentGeometryDerivatives()
  void mortarSegmentGeometryDerivatives3d(
      const Elem & msm_elem,
      const std::function<ADPoint(const Elem &, unsigned int)> & coordinate,
      const std::unordered_map<const Node *, ADRealVectorValue> & nodal_normals,
      const libMesh::QBase & qrule_msm,
      const std::vector<Point> & secondary_xi,
      const std::vector<Point> & primary_xi,
      std::vector<ADPoint> & ad_secondary_xi,
      std::vector<ADPoint> & ad_primary_xi,
      std::vector<ADPoint> & msm_nodes) const;

  /**
   * Write the mortar segment mesh to exodus
   */
  void outputMortarMesh();

  /**
   * @returns A string uniquely identifying this mortar interface
   */
  std::string mortarInterfaceName() const;

  /**
   * build the \p _mortar_interface_coupling data
   */
  void buildCouplingInformation();

  /// The Moose app
  MooseApp & _app;

  /// Reference to the mesh stored in equation_systems.
  MeshBase & _mesh;

  /// The boundary ids corresponding to all the secondary surfaces.
  std::set<BoundaryID> _secondary_requested_boundary_ids;

  /// The boundary ids corresponding to all the primary surfaces.
  std::set<BoundaryID> _primary_requested_boundary_ids;

  /// A list of primary/secondary boundary id pairs corresponding to each
  /// side of the mortar interface.
  std::vector<std::pair<BoundaryID, BoundaryID>> _primary_secondary_boundary_id_pairs;

  /// Map from nodes to connected lower-dimensional elements on the secondary/primary subdomains.
  std::unordered_map<dof_id_type, std::vector<const Elem *>> _nodes_to_secondary_elem_map;
  std::unordered_map<dof_id_type, std::vector<const Elem *>> _nodes_to_primary_elem_map;

  /// Similar to the map above, but associates a (Secondary Node, Secondary Elem)
  /// pair to a (xi^(2), primary Elem) pair. This allows a single secondary node, which is
  /// potentially connected to two elements on the secondary side, to be associated with
  /// multiple primary Elem/xi^(2) values to handle the case where the primary and secondary
  /// nodes are "matching".
  /// In this configuration:
  ///
  ///    A     B
  /// o-----o-----o  (secondary orientation ->)
  ///       |
  ///       v
  /// ------x------ (primary orientation <-)
  ///    C     D
  ///
  /// The entries in the map should be:
  /// (Elem A, Node 1) -> (Elem C, xi^(2)=-1)
  /// (Elem B, Node 0) -> (Elem D, xi^(2)=+1)
  std::unordered_map<std::pair<const Node *, const Elem *>, std::pair<Real, const Elem *>>
      _secondary_node_and_elem_to_xi2_primary_elem;

  /// Same type of container, but for mapping (Primary Node ID, Primary Node,
  /// Primary Elem) -> (xi^(1), Secondary Elem) where they are inverse-projected along
  /// the nodal normal direction. Note that the first item of the key, the primary
  /// node ID, is important for storing the key-value pairs in a consistent order
  /// across processes, e.g. this container has to be ordered!
  std::map<std::tuple<dof_id_type, const Node *, const Elem *>, std::pair<Real, const Elem *>>
      _primary_node_and_elem_to_xi1_secondary_elem;

  /// 1D Mesh of mortar segment elements which gets built by the call
  /// to build_mortar_segment_mesh().
  std::unique_ptr<MeshBase> _mortar_segment_mesh;

  /// Map between Elems in the mortar segment mesh and their info
  /// structs. This gets filled in by the call to
  /// build_mortar_segment_mesh().
  std::unordered_map<const Elem *, MortarSegmentInfo> _msm_elem_to_info;

  /// Keeps track of the mapping between lower-dimensional elements and
  /// the side_id of the interior_parent which they are.
  std::unordered_map<const Elem *, unsigned int> _lower_elem_to_side_id;

  /// A list of primary/secondary subdomain id pairs corresponding to each
  /// side of the mortar interface.
  std::vector<std::pair<SubdomainID, SubdomainID>> _primary_secondary_subdomain_id_pairs;

  /// The secondary/primary lower-dimensional boundary subdomain ids are the
  /// secondary/primary *boundary* ids
  std::set<SubdomainID> _secondary_boundary_subdomain_ids;
  std::set<SubdomainID> _primary_boundary_subdomain_ids;

  /// Used by the AugmentSparsityOnInterface functor to determine
  /// whether a given Elem is coupled to any others across the gap, and
  /// to explicitly set up the dependence between interior_parent()
  /// elements on the secondary side and their lower-dimensional sides
  /// which are on the interface. This latter type of coupling must be
  /// explicitly declared when there is no primary_elem for a given
  /// mortar segment and you are using e.g.  a P^1-P^0 discretization
  /// which does not induce the coupling automatically.
  std::unordered_map<dof_id_type, std::unordered_set<dof_id_type>> _mortar_interface_coupling;

  /// Container for storing the nodal normal vector associated with each secondary node.
  std::unordered_map<const Node *, Point> _secondary_node_to_nodal_normal;

  /// Container for storing the nodal tangent/binormal vectors associated with each secondary node
  /// (Householder approach).
  std::unordered_map<const Node *, std::array<Point, 2>> _secondary_node_to_hh_nodal_tangents;

  /// Map from full dimensional secondary element id to lower dimensional secondary element
  std::unordered_map<dof_id_type, const Elem *> _secondary_element_to_secondary_lowerd_element;

  /// List of inactive lagrange multiplier nodes owned by this processor (for nodal variables)
  std::unordered_set<const Node *> _inactive_local_lm_nodes;

  /// List of inactive lagrange multiplier nodes (for elemental variables)
  std::unordered_set<const Elem *> _inactive_local_lm_elems;

  /// We maintain a mapping from lower-dimensional secondary elements in the original mesh to (sets
  /// of) elements in mortar_segment_mesh.  This allows us to quickly determine which elements need
  /// to be split.
  std::unordered_map<dof_id_type, std::set<Elem *, CompareDofObjectsByID>>
      _secondary_elems_to_mortar_segments;

  /// All the secondary interior parent subdomain IDs associated with the mortar mesh
  std::set<SubdomainID> _secondary_ip_sub_ids;

  /// All the subdomain IDs of the primary interior associated with the mortar mesh (see
  /// primaryInternalSubIDs())
  std::set<SubdomainID> _primary_internal_sub_ids;

  /**
   * Helper function responsible for projecting secondary nodes
   * onto primary elements for a single primary/secondary pair. Called by the class member
   * AutomaticMortarGeneration::project_secondary_nodes().
   */
  void projectSecondaryNodesSinglePair(SubdomainID lower_dimensional_primary_subdomain_id,
                                       SubdomainID lower_dimensional_secondary_subdomain_id);

  /**
   * Helper function used internally by AutomaticMortarGeneration::project_primary_nodes().
   */
  void projectPrimaryNodesSinglePair(SubdomainID lower_dimensional_primary_subdomain_id,
                                     SubdomainID lower_dimensional_secondary_subdomain_id);

  /**
   * Process aligned nodes
   * @returns whether mortar segment(s) were created
   */
  bool processAlignedNodes(const Node & secondary_node,
                           const Node & primary_node,
                           const std::vector<const Elem *> * secondary_node_neighbors,
                           const std::vector<const Elem *> * primary_node_neighbors,
                           const VectorValue<Real> & nodal_normal,
                           const Elem & candidate_element,
                           std::set<const Elem *> & rejected_element_candidates);

  /// Whether to print debug output
  const bool _debug;

  /// Whether this object is on the displaced mesh
  const bool _on_displaced;

  /// Whether this object will be generating a mortar segment mesh for periodic constraints
  const bool _periodic;

  /// Whether the mortar segment mesh is distributed
  const bool _distributed;

  /// Whether buildCouplingInformation() also gathers the couplings of nonlocal secondary
  /// lower-dimensional elements
  bool _nonlocal_secondary_couplings = false;

  /// Newton solve tolerance for node projections
  Real _newton_tolerance = 1e-12;

  /// Tolerance for checking projection xi values. Usually we are checking whether we projected onto
  /// a certain element (in which case -1 <= xi <= 1) or whether we should have *already* projected
  /// a primary node (in which case we error if abs(xi) is sufficiently close to 1)
  Real _xi_tolerance = 1e-6;

  /// Flag to enable regressed treatment of edge dropping where all LM DoFs on edge dropping element
  /// are strongly set to 0.
  const bool _correct_edge_dropping;

  /// Parameter to control which angle (in degrees) is admissible for the creation of mortar segments.
  /// If set to a value close to zero, very oblique projections are allowed, which can result in mortar
  /// segments solving physics not meaningfully and overprojection of primary nodes onto the mortar
  /// segment mesh in extreme cases. This parameter is mostly intended for mortar mesh debugging purposes in 2D.
  const Real _minimum_projection_angle;

  /// Method used to define the local projection planes for 3D secondary subpatches.
  const Mortar3DSubpatchPlane _mortar_3d_subpatch_plane;

  /// Triangulation mode used for clipped 3D mortar polygons.
  const MortarSegmentTriangulationMode _triangulation_mode;

  /// Whether already-triangular clipped polygons should still be centroid-subdivided.
  const bool _triangulate_triangles;

  /// Method used to map 3D mortar segment quadrature points to primary and secondary faces.
  const Mortar3DQuadraturePointMapping _mortar_3d_qp_mapping;

  /// Whether AD includes the displacement dependence of the mortar segment geometry
  const bool _segment_geometry_derivatives;

  /// Reference-coordinate data used only by the reference-interpolation mapping mode.
  std::unordered_map<const Elem *, MortarSegmentReferencePoints> _msm_elem_to_reference_points;

  /// Map from 3D mortar segment elements to the origins of their nodes. Only filled when
  /// _segment_geometry_derivatives is true.
  std::unordered_map<const Elem *, MortarSegmentNodeOrigins> _msm_elem_to_node_origins;

  /// Storage for the input parameters used by the mortar nodal geometry output
  std::unique_ptr<InputParameters> _output_params;

  /// Cached per-rank starting ID for 3D MSM nodes/elements. nullopt forces recomputation on next
  /// buildMortarSegmentMesh3d() call. Reset by meshChanged() on topology change so the allgather
  /// is skipped for displaced-mesh residual updates that only move nodes.
  std::optional<dof_id_type> _msm_node_id_start;

  /// Debugging container for printing information about fraction of successful projections for
  /// secondary nodes. If !_debug then this should always be empty
  std::unordered_set<dof_id_type> _projected_secondary_nodes;

  /// Secondary nodes that failed to project
  std::unordered_set<dof_id_type> _failed_secondary_node_projections;

  friend class MortarNodalGeometryOutput;
  friend class AugmentSparsityOnInterface;
};

inline const std::pair<BoundaryID, BoundaryID> &
AutomaticMortarGeneration::primarySecondaryBoundaryIDPair() const
{
  mooseAssert(_primary_secondary_boundary_id_pairs.size() == 1,
              "We currently only support a single boundary pair per mortar generation object");

  return _primary_secondary_boundary_id_pairs.front();
}
