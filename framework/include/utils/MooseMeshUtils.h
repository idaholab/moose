//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include <functional>
#include <optional>

#include "libmesh/replicated_mesh.h"
#include "libmesh/boundary_info.h"

#include "MooseUtils.h"
#include "MooseTypes.h"
#include "FaceInfo.h"
#include "MeshGenerator.h"

// Utilities for MeshBase
// Many of these utilities could live in libMesh, and in fact, before adding a new one here
// you should also check mesh_tools.h in libMesh to see if it does not exist there already.

namespace MooseMeshUtils
{

// Used to temporarily store information about which lower-dimensional
// sides to add and what subdomain id to use for the added sides.
struct ElemSidePair
{
  ElemSidePair(Elem * elem_in, unsigned short int side_in) : elem(elem_in), side(side_in) {}

  Elem * elem;
  unsigned short int side;
};

/**
 * Merges the boundary IDs of boundaries that have the same names
 * but different IDs.
 * @param mesh The input mesh whose boundaries we will modify
 */
void mergeBoundaryIDsWithSameName(MeshBase & mesh);

/**
 * Changes the old boundary ID to a new ID in the mesh
 *
 * @param mesh the mesh
 * @param old_id the old boundary id
 * @param new_id the new boundary id
 * @param delete_prev whether to delete the previous boundary id from the mesh
 */
void changeBoundaryId(MeshBase & mesh,
                      const libMesh::boundary_id_type old_id,
                      const libMesh::boundary_id_type new_id,
                      bool delete_prev);

/**
 * Changes the old subdomain ID to a new ID in the mesh
 *
 * @param mesh the mesh
 * @param old_id the old subdomain id
 * @param new_id the new subdomain id
 */
void
changeSubdomainId(MeshBase & mesh, const subdomain_id_type old_id, const subdomain_id_type new_id);

/**
 * Gets the boundary IDs with their names.
 *
 * The ordering of the returned boundary ID vector matches the vector of the boundary
 * names in \p boundary_name.
 *
 * When a boundary name is not available in the mesh, if \p generate_unknown is true
 * a non-existant boundary ID will be returned, otherwise a BoundaryInfo::invalid_id
 * will be returned.
 *
 * If generate_unknown is true and !mesh.preparation().has_boundary_id_sets, this
 * must be called across all ranks for synchronization.
 */
std::vector<BoundaryID> getBoundaryIDs(const libMesh::MeshBase & mesh,
                                       const std::vector<BoundaryName> & boundary_name,
                                       bool generate_unknown,
                                       const std::set<BoundaryID> & mesh_boundary_ids);

/**
 * Gets the boundary IDs with their names.
 *
 * The ordering of the returned boundary ID vector matches the vector of the boundary
 * names in \p boundary_name.
 *
 * When a boundary name is not available in the mesh, if \p generate_unknown is true
 * a non-existant boundary ID will be returned, otherwise a BoundaryInfo::invalid_id
 * will be returned.
 *
 * If generate_unknown is true and !mesh.preparation().has_boundary_id_sets, this
 * must be called across all ranks for synchronization.
 */
std::vector<BoundaryID> getBoundaryIDs(const libMesh::MeshBase & mesh,
                                       const std::vector<BoundaryName> & boundary_name,
                                       bool generate_unknown);

/**
 * Gets the boundary IDs into a set with their names.
 *
 * Because libMesh allows the same boundary to have multiple different boundary names,
 * the size of the returned boundary ID set may be smaller than the size of the boundary
 * name vector.
 *
 * When a boundary name is not available in the mesh, if \p generate_unknown is true
 * a non-existant boundary ID will be returned, otherwise a BoundaryInfo::invalid_id
 * will be returned.
 *
 * If generate_unknown is true and !mesh.preparation().has_boundary_id_sets, this
 * must be called across all ranks for synchronization.
 */
std::set<BoundaryID> getBoundaryIDSet(const libMesh::MeshBase & mesh,
                                      const std::vector<BoundaryName> & boundary_name,
                                      bool generate_unknown);

/**
 * Gets the boundary ID associated with the given BoundaryName.
 *
 * This is needed because the BoundaryName can be either an ID or a name.
 * If it is a name, the mesh is queried for the ID associated with said name.
 */
BoundaryID getBoundaryID(const BoundaryName & boundary_name, const MeshBase & mesh);

/**
 * Get all boundary names and IDs from a mesh
 * @param mesh the mesh of interest
 * @return a set of pairs of boundary names and ids
 */
std::set<std::pair<BoundaryName, BoundaryID>>
getAllBoundaryNamesAndIDs(const libMesh::MeshBase & mesh);

/**
 * Gets the subdomain ID associated with the given SubdomainName.
 *
 * This is needed because the SubdomainName can be either an ID or a name.
 * If it is a name, the mesh is queried for the ID associated with said name.
 */
SubdomainID getSubdomainID(const SubdomainName & subdomain_name, const MeshBase & mesh);

/**
 * Get the associated subdomainIDs for the subdomain names that are passed in.
 *
 * @param mesh The mesh
 * @param subdomain_name The names of the subdomains
 * @return The subdomain ids from the passed subdomain names.
 */
std::vector<subdomain_id_type> getSubdomainIDs(const libMesh::MeshBase & mesh,
                                               const std::vector<SubdomainName> & subdomain_name);
std::set<subdomain_id_type> getSubdomainIDs(const libMesh::MeshBase & mesh,
                                            const std::set<SubdomainName> & subdomain_name);

/**
 * Find two entries of a subdomain list that refer to the same subdomain,
 * for example once by name and once by id. Non-numeric names that the mesh does not define
 * are skipped.
 *
 * @param mesh The mesh
 * @param subdomain_names The subdomain names or ids
 * @return The first two entries that name the same subdomain, if any
 */
std::optional<std::pair<SubdomainName, SubdomainName>>
findRepeatedSubdomain(const libMesh::MeshBase & mesh,
                      const std::vector<SubdomainName> & subdomain_names);

/**
 * @param repeated Two entries of a subdomain list that name the same subdomain, as returned by
 * findRepeatedSubdomain()
 * @return The error message for a subdomain listed more than once
 */
std::string repeatedSubdomainMessage(const std::pair<SubdomainName, SubdomainName> & repeated);

/**
 * Get all subdomain names and ids from a mesh
 * @param mesh the mesh of interest
 * @return a set of pairs of subdomain names and ids
 */
std::set<std::pair<SubdomainName, SubdomainID>>
getAllSubdomainNamesAndIDs(const libMesh::MeshBase & mesh);

/**
 * Calculates the centroid of a MeshBase.
 * @param mesh input mesh whose centroid needs to be calculated. It must be partitioned, as
 * the centroid is summed over the local elements
 * @return a Point corresponding to the mesh centroid
 */
Point meshCentroidCalculator(const MeshBase & mesh);

/**
 * Calculates the centroid of a boundary on a mesh
 * @param boundary boundary to compute the centroid of
 * @param mesh input mesh holding the boundary whose centroid needs to be calculated
 * @return a Point corresponding to the boundary centroid
 */
Point boundaryCentroidCalculator(const BoundaryName & boundary, MeshBase & mesh);

/**
 * Calculates the side-volume weighted (side-vertex) average normal of a boundary on a mesh
 * @param boundary boundary to compute the weighted normal of
 * @param mesh input mesh holding the boundary whose averaged normal needs to be calculated
 * @return a Point corresponding to the boundary weighted normal
 */
RealVectorValue boundaryWeightedNormal(const BoundaryName & boundary, MeshBase & mesh);

/**
 * Compute a coordinate transformation volume integration factor
 * @param point The libMesh \p Point in space where we are evaluating the factor
 * @param factor The output of this function. Would be 1 for cartesian coordinate systems, 2*pi*r
 * for cylindrical coordinate systems, and 4*pi*r^2 for spherical coordinate systems
 * @param coord_type The coordinate system type, e.g. cartesian (COORD_XYZ), cylindrical (COORD_RZ),
 * or spherical (COORD_RSPHERICAL)
 * @param rz_radial_coord The index at which to index \p point for the radial coordinate when in a
 * cylindrical coordinate system
 */
template <typename P, typename C>
void
coordTransformFactor(const P & point,
                     C & factor,
                     const Moose::CoordinateSystemType coord_type,
                     const unsigned int rz_radial_coord = libMesh::invalid_uint)
{
  switch (coord_type)
  {
    case Moose::COORD_XYZ:
      factor = 1.0;
      break;
    case Moose::COORD_RZ:
    {
      mooseAssert(rz_radial_coord != libMesh::invalid_uint,
                  "Must pass in a valid rz radial coordinate");
      factor = 2 * M_PI * point(rz_radial_coord);
      break;
    }
    case Moose::COORD_RSPHERICAL:
      factor = 4 * M_PI * point(0) * point(0);
      break;
    default:
      mooseError("Unknown coordinate system");
  }
}

/**
 * Computes the distance to a general axis
 *
 * @param[in] point  Point for which to compute distance from axis
 * @param[in] origin  Axis starting point
 * @param[in] direction  Axis direction
 */
template <typename P, typename C>
C
computeDistanceToAxis(const P & point, const Point & origin, const RealVectorValue & direction)
{
  return (point - origin).cross(direction).norm();
}

/**
 * Computes the maximum distance from all nodes of a mesh to a general axis
 *
 * @param[in] mesh mesh to get the distance from
 * @param[in] origin  Axis starting point
 * @param[in] direction  Axis direction
 */
Real computeMaxDistanceToAxis(const MeshBase & mesh,
                              const Point & origin,
                              const RealVectorValue & direction);

/**
 * Computes a coordinate transformation factor for a general axisymmetric axis
 *
 * @param[in] point  The libMesh \p Point in space where we are evaluating the factor
 * @param[in] axis  The pair of values defining the general axisymmetric axis.
 *                  Respectively, the values are the axis starting point and direction.
 * @param[out] factor  The coordinate transformation factor
 */
template <typename P, typename C>
void
coordTransformFactorRZGeneral(const P & point,
                              const std::pair<Point, RealVectorValue> & axis,
                              C & factor)
{
  factor = 2 * M_PI * computeDistanceToAxis<P, C>(point, axis.first, axis.second);
}

inline void
computeFiniteVolumeCoords(FaceInfo & fi,
                          const Moose::CoordinateSystemType coord_type,
                          const unsigned int rz_radial_coord = libMesh::invalid_uint)
{
  coordTransformFactor(fi.faceCentroid(), fi.faceCoord(), coord_type, rz_radial_coord);
}

/**
 * Create a new set of element-wise IDs by finding unique combinations of existing extra ID values
 *
 * This function finds the unique combinations by recursively calling itself for extra ID inputs. In
 * the recursive calling, the new unique combinations is determined by combining the extra ID value
 * of current level and the unique combination determined in the previous level in recursion. In the
 * lowest level of recursion, the base combination is set by the unique ID values of the
 * corresponding extra ID.
 *
 * @param mesh input mesh
 * @param block_ids block ids
 * @param extra_ids extra ids
 * @return map of element id to new extra id
 **/
std::unordered_map<dof_id_type, dof_id_type>
getExtraIDUniqueCombinationMap(const MeshBase & mesh,
                               const std::set<SubdomainID> & block_ids,
                               std::vector<ExtraElementIDName> extra_ids);

/**
 * Decides whether all the Points of a vector of Points are in a plane that is defined by a normal
 * vector and an inplane Point
 * @param vec_pts vector of points to be examined
 * @param plane_nvec normal vector of the plane
 * @param fixed_pt a Point in the plane
 * @return whether all the Points are in the given plane
 */
bool isCoPlanar(const std::vector<Point> & vec_pts, const Point plane_nvec, const Point fixed_pt);

/**
 * Decides whether all the Points of a vector of Points are in a plane with a given normal vector
 * @param vec_pts vector of points to be examined
 * @param plane_nvec normal vector of the plane
 * @return whether all the Points are in the same plane with the given normal vector
 */
bool isCoPlanar(const std::vector<Point> & vec_pts, const Point plane_nvec);

/**
 * Decides whether all the Points of a vector of Points are coplanar
 * @param vec_pts vector of points to be examined
 * @return whether all the Points are in a same plane
 */
bool isCoPlanar(const std::vector<Point> & vec_pts);

/**
 * Checks input mesh and returns max(block ID) + 1, which represents
 * a block ID that is not currently in use in the mesh
 * @param input mesh over which to compute the next free block id
 */
SubdomainID getNextFreeSubdomainID(MeshBase & input_mesh);

/**
 * Renumber the subdomains of a mesh about to be stitched into another so that the subdomain names
 * of both meshes survive the stitching. Subdomains sharing a name are merged onto the primary
 * mesh's ID, while a subdomain whose ID is already used for a different name in the primary mesh
 * is moved to a free ID. Both meshes are modified: the secondary mesh's elements are renumbered,
 * and the names of the moved subdomains are added to the primary mesh.
 * @param mesh the primary mesh, which the secondary mesh will be stitched into
 * @param secondary_mesh the mesh to be stitched in, whose subdomains are renumbered
 * @param merge_same_name_across_ids whether to merge subdomains that share a name but not an ID.
 *                                   If false, such a pair is left for the caller to handle, which
 *                                   lets a caller that considers it an error keep reporting one
 * @return the remapping applied to the secondary mesh, from old to new subdomain ID
 */
std::unordered_map<subdomain_id_type, subdomain_id_type> remapSecondarySubdomainIDsForStitching(
    MeshBase & mesh, MeshBase & secondary_mesh, bool merge_same_name_across_ids = true);

/**
 * Renumber the boundaries of a mesh about to be stitched into another so that the boundary names
 * of both meshes survive the stitching. A boundary whose ID is already used for a different name
 * in the primary mesh is moved to a free ID; boundaries sharing a name keep their ID so that they
 * still merge. Only the secondary mesh is modified.
 * @param mesh the primary mesh, which the secondary mesh will be stitched into
 * @param secondary_mesh the mesh to be stitched in, whose boundaries are renumbered
 * @param ids_to_preserve boundary IDs to leave alone, such as the temporary IDs identifying the
 *                        surfaces being stitched together
 * @return the remapping applied to the secondary mesh, from old to new boundary ID
 */
std::unordered_map<boundary_id_type, boundary_id_type>
remapSecondaryBoundaryIDsForStitching(MeshBase & mesh,
                                      MeshBase & secondary_mesh,
                                      const std::set<boundary_id_type> & ids_to_preserve = {});

/**
 * Checks input mesh and returns the largest boundary ID in the mesh plus one, which is
 * a boundary ID in the mesh that is not currently in use
 * @param input mesh over which to compute the next free boundary ID
 */
BoundaryID getNextFreeBoundaryID(MeshBase & input_mesh);

/**
 * Whether a particular subdomain ID exists in the mesh
 * @param input mesh over which to determine subdomain IDs
 * @param subdomain ID
 */
bool hasSubdomainID(const MeshBase & input_mesh, const SubdomainID & id);

/**
 * Whether a particular subdomain name exists in the mesh
 * @param input mesh over which to determine subdomain names
 * @param subdomain name
 */
bool hasSubdomainName(const MeshBase & input_mesh, const SubdomainName & name);

/**
 * Whether a particular boundary ID exists in the mesh
 * @param input mesh over which to determine boundary IDs
 * @param boundary ID
 */
bool hasBoundaryID(const MeshBase & input_mesh, const BoundaryID id);

/**
 * Whether a particular boundary name exists in the mesh.
 *
 * This returns true if \c name is non-empty and is a name (not ID) that exists.
 *
 * @param mesh mesh over which to determine boundary names
 * @param name boundary name
 */
bool hasBoundaryName(const MeshBase & mesh, const BoundaryName & name);

/**
 * Whether a particular boundary name or ID exists in the mesh.
 *
 * This returns true if \c name_or_id is non-empty and either a name or ID that exists.
 *
 * @param mesh mesh over which to determine boundary names
 * @param name_or_id boundary name or ID
 */
bool hasBoundaryNameOrID(const MeshBase & mesh, const BoundaryName & name_or_id);

/**
 * Convert a list of sides in the form of a vector of pairs of node ids into a list of ordered nodes
 * based on connectivity
 * @param node_assm vector of pairs of node ids that represent the sides
 * @param elem_id_list vector of element ids that represent the elements that contain the sides
 * @param midpoint_node_list vector of node ids that represent the midpoints of the sides for
 * quadratic sides
 * @param ordered_node_list vector of node ids that represent the ordered nodes
 * @param ordered_elem_id_list vector of element corresponding to the ordered nodes
 * */
void makeOrderedNodeList(std::vector<std::pair<dof_id_type, dof_id_type>> & node_assm,
                         std::vector<dof_id_type> & elem_id_list,
                         std::vector<dof_id_type> & midpoint_node_list,
                         std::vector<dof_id_type> & ordered_node_list,
                         std::vector<dof_id_type> & ordered_elem_id_list);

/**
 * Convert a list of sides in the form of a vector of pairs of node ids into a list of ordered nodes
 * based on connectivity
 * @param node_assm vector of pairs of node ids that represent the sides
 * @param elem_id_list vector of element ids that represent the elements that contain the sides
 * @param ordered_node_list vector of node ids that represent the ordered nodes
 * @param ordered_elem_id_list vector of element corresponding to the ordered nodes
 * */
void makeOrderedNodeList(std::vector<std::pair<dof_id_type, dof_id_type>> & node_assm,
                         std::vector<dof_id_type> & elem_id_list,
                         std::vector<dof_id_type> & ordered_node_list,
                         std::vector<dof_id_type> & ordered_elem_id_list);

/**
 * Converts a given name (BoundaryName or SubdomainName) that is known to only contain digits into a
 * corresponding ID (BoundaryID or SubdomainID) and performs bounds checking to ensure that overflow
 * doesn't happen.
 * @param name Name that is to be converted into an ID.
 * @return ID type corresponding to the type of name.
 */
template <typename T, typename Q>
Q
getIDFromName(const T & name)
{
  if (!MooseUtils::isDigits(name))
    mooseError(
        "'name' ", name, " should only contain digits that can be converted to a numerical type.");
  long long id = std::stoll(name);
  Q id_Q = Q(id);
  if (id < std::numeric_limits<Q>::min() || id > std::numeric_limits<Q>::max())
    mooseError(MooseUtils::prettyCppType<T>(&name),
               " ",
               name,
               " is not within the numeric limits of the expected ID type ",
               MooseUtils::prettyCppType<Q>(&id_Q),
               ".");

  return id_Q;
}

/**
 * Swap two nodes within an element
 * @param elem element whose nodes need to be swapped
 * @param nd1 index of the first node to be swapped
 * @param nd2 index of the second node to be swapped
 */
void swapNodesInElem(Elem & elem, const unsigned int nd1, const unsigned int nd2);

/**
 * Reprocess the swap related input parameters to make pairs out of them to ease further processing
 * @param class_name name of the mesh generator class used for exception messages
 * @param id_name name of the parameter to be swapped used for exception messages
 * @param id_swaps vector of vectors of the ids to be swapped
 * @param id_swap_pairs vector of maps of the swapped pairs
 * @param row_index_shift shift to be applied to the row index in the exception messages (useful
 * when this method is utilized to process a fraction of a long vector)
 */
template <typename T>
void
idSwapParametersProcessor(const std::string & class_name,
                          const std::string & id_name,
                          const std::vector<std::vector<T>> & id_swaps,
                          std::vector<std::unordered_map<T, T>> & id_swap_pairs,
                          const unsigned int row_index_shift = 0)
{
  id_swap_pairs.resize(id_swaps.size());
  for (const auto i : index_range(id_swaps))
  {
    const auto & swaps = id_swaps[i];
    auto & swap_pairs = id_swap_pairs[i];

    if (swaps.size() % 2)
      throw MooseException("Row ",
                           row_index_shift + i + 1,
                           " of ",
                           id_name,
                           " in ",
                           class_name,
                           " does not contain an even number of entries! Num entries: ",
                           swaps.size());

    swap_pairs.reserve(swaps.size() / 2);
    for (unsigned int j = 0; j < swaps.size(); j += 2)
      swap_pairs[swaps[j]] = swaps[j + 1];
  }
}

/**
 * Reprocess the elem_integers_swaps into maps so they are easier to use
 * @param class_name name of the mesh generator class used for exception messages
 * @param num_sections number of sections in the mesh
 * @param num_integers number of extra element integers in the mesh
 * @param elem_integers_swaps vector of vectors of vectors of extra element ids to be swapped
 * @param elem_integers_swap_pairs vector of maps of the swapped pairs
 */
void extraElemIntegerSwapParametersProcessor(
    const std::string & class_name,
    const unsigned int num_sections,
    const unsigned int num_integers,
    const std::vector<std::vector<std::vector<dof_id_type>>> & elem_integers_swaps,
    std::vector<std::unordered_map<dof_id_type, dof_id_type>> & elem_integers_swap_pairs);

/**
 * Build a lower-dimensional mesh from a boundary of an input mesh
 * Note: The lower-dimensional mesh will only have one subdomain and one boundary.
 *       Error will be thrown if the mesh does not have the boundary.
 *       This function works only with replicated mesh, for similar functionality with
 *       distributed meshes, please refer to LowerDBlockFromSidesetGenerator generator.
 * @param input_mesh  The input mesh
 * @param boundary_id The boundary id
 */
std::unique_ptr<ReplicatedMesh> buildBoundaryMesh(const MeshBase & input_mesh,
                                                  const boundary_id_type boundary_id);

/**
 * Build a loop mesh of edges from the contiguous 2D boundary of 2D input mesh
 * Note: The lower-dimensional mesh will only have one subdomain.
 *       An error will be thrown if the mesh does not have the boundary.
 * Note: currently, the boundary_id must be a nodeset!
 * @param input_mesh  The input mesh
 * @param boundary_id The boundary id
 */
std::unique_ptr<ReplicatedMesh> buildLoopBoundaryOf2DMesh(const MeshBase & input_mesh,
                                                          const boundary_id_type boundary_id);

/**
 * Build a map from the node ids to all element ids they are part of for the nodes on a particular
 * nodeset
 * @param input_mesh  The input mesh to get the map for
 * @param boundary_id The boundary id of interest
 */
std::unordered_map<dof_id_type, std::unordered_set<dof_id_type>>
buildBoundaryNodeToElemMap(const MeshBase & input_mesh, const boundary_id_type boundary_id);

/**
 * Get all the nodes on that particular boundary, whether a nodeset or a sideset.
 * Note: if the mesh has both a nodeset and a sideset with the same ID, they will both be considered
 *       If this is undesirable, renumber one of them prior to calling this routine
 * @param input_mesh  The input mesh to get the map for
 * @param boundary_id The boundary id of interest
 */
std::set<dof_id_type> getBoundaryNodes(const MeshBase & mesh, const BoundaryID boundary_id);

/**
 * Create a new subdomain by generating new side elements from a list of sidesets in a given mesh.
 * @param mesh The mesh to work on
 * @param boundary_names The names of the sidesets to be used to create the new subdomain
 * @param new_subdomain_id The ID of the new subdomain to be created based on the sidesets
 * @param new_subdomain_name The name of the new subdomain to be created based on the sidesets
 * @param type_name The type of the mesh generator that is calling this method, used for error
 *                  messages and debugging purposes.
 */
void createSubdomainFromSidesets(MeshBase & mesh,
                                 std::vector<BoundaryName> boundary_names,
                                 const SubdomainID new_subdomain_id,
                                 const SubdomainName & new_subdomain_name);

/**
 * Convert a list of blocks in a given mesh to a standalone new mesh.
 * @param source_mesh The source mesh from which the blocks will be converted
 * @param target_mesh The target mesh to which the blocks will be converted
 * @param target_blocks The names of the blocks to be converted to the target mesh
 */
void convertBlockToMesh(MeshBase & source_mesh,
                        MeshBase & target_mesh,
                        const std::vector<SubdomainName> & target_blocks);

/**
 * Helper function for copying one mesh into another
 * @param mg The mesh generator calling this function
 * @param destination The mesh to copy into
 * @param source The mesh to copy from
 * @param avoid_merging_subdomains If true, subdomain IDs in the source mesh will
 * be offset to avoid merging with subdomain IDs in the destination mesh
 * @param avoid_merging_boundaries If true, boundary IDs in the source mesh will
 * be offset to avoid merging with boundary IDs in the destination mesh
 * @param communicator The communicator for parallel operations
 * @param skip_preparation If true, the destination mesh is not prepared after the copy. A caller
 * that copies many meshes in a row should set this and prepare the destination once at the end,
 * since preparing it after every copy makes the total cost quadratic in the number of copies.
 */
void copyIntoMesh(MeshGenerator & mg,
                  UnstructuredMesh & destination,
                  const UnstructuredMesh & source,
                  const bool avoid_merging_subdomains,
                  const bool avoid_merging_boundaries,
                  const Parallel::Communicator & communicator,
                  const bool skip_preparation = false);

/**
 * Generates meshes from edges connecting a list of points.
 * @param mesh The mesh to be built
 * @param points The list of points defining the polyline
 * @param loop Whether the polyline is a closed loop
 * @param start_boundary The boundary name to assign to the start of the polyline (if
 * not a loop)
 * @param end_boundary The boundary name to assign to the end of the polyline (if
 * not a loop)
 * @param nums_edges_between_points The numbers of edges to create between each pair of points
 *  (if only one number is given, it is used for all point pairs)
 */
void buildPolyLineMesh(MeshBase & mesh,
                       const std::vector<Point> & points,
                       const bool loop,
                       const BoundaryName & start_boundary,
                       const BoundaryName & end_boundary,
                       const std::vector<unsigned int> & nums_edges_between_points);

/**
 * Generates meshes from edges connecting a list of points, with optional midpoints to produce
 * Edge3 elements so as to enable quadratic meshing. If mid_points is empty, Edge2 elements are
 * produced.
 * @param mesh The mesh to be built
 * @param points The list of points defining the polyline
 * @param mid_points The optional list of midpoints corresponding to the segments for quadratic
 * elements. if provided, it must contains exactly one midpoint per segment and
 * nums_edges_between_points must be unity for every segment.
 * @param loop Whether the polyline is a closed loop
 * @param start_boundary The boundary name to assign to the start of the polyline (if
 * not a loop)
 * @param end_boundary The boundary name to assign to the end of the polyline (if
 * not a loop)
 * @param nums_edges_between_points The numbers of edges to create between each pair of points
 *  (if only one number is given, it is used for all point pairs)
 */
void buildPolyLineMesh(MeshBase & mesh,
                       const std::vector<Point> & points,
                       const std::vector<Point> & mid_points,
                       const bool loop,
                       const BoundaryName & start_boundary,
                       const BoundaryName & end_boundary,
                       const std::vector<unsigned int> & nums_edges_between_points);

/**
 * Generates meshes from edges connecting a list of points. Note that we do not support
 * max_elem_size and quadratic mid points at the same time as we cannot pre-determine the number of
 * mid points needed for quadratic elements when max_elem_size is specified.
 * @param mesh The mesh to be built
 * @param points The list of points defining the polyline
 * @param loop Whether the polyline is a closed loop
 * @param start_boundary The boundary name to assign to the start of the polyline (if
 * not a loop)
 * @param end_boundary The boundary name to assign to the end of the polyline (if
 * not a loop)
 * @param max_elem_size The maximum element size for the mesh
 */
void buildPolyLineMesh(MeshBase & mesh,
                       const std::vector<Point> & points,
                       const bool loop,
                       const BoundaryName & start_boundary,
                       const BoundaryName & end_boundary,
                       const Real max_elem_size);

/**
 * Adds a sideset for the external boundary of the mesh (e.g. all element sides with no neighbors)
 * @param mesh the mesh to modify
 * @param extern_bid the ID to assign to the external boundary
 * @param has_external_bid false if all elements of the mesh are internal (for example a sphere
 * shell)
 */
void addExternalBoundary(MeshBase & mesh, const BoundaryID extern_bid, bool & has_external_bid);

/**
 * Match the points of a nodal quadrature rule (e.g. QNodal on a side of a parent element) to the
 * nodes of an element at the same physical locations. The quadrature ordering is not guaranteed to
 * match the node ordering of the element, especially for higher-order faces, so the association
 * is built geometrically so each quadrature value is attached to the node at the same physical
 * point.
 * @param elem the element whose nodes are matched
 * @param q_points the physical locations of the nodal quadrature points
 * @return a map from each quadrature point index to the local index of the matching node
 */
std::vector<unsigned int> nodalQuadraturePointToNodeMap(const Elem & elem,
                                                        const std::vector<Point> & q_points);

/**
 * Stitch a list of meshes into one by repeatedly stitching neighboring pairs, so that the cost
 * is O(N log N) in the number of meshes N instead of the O(N^2) of stitching each mesh onto one
 * growing mesh. The left mesh of each pair absorbs the right one, and a stitch appends the
 * elements of the right mesh after those of the left, so the elements of the result are those of
 * meshes[0], then meshes[1], and so on. A node shared by several meshes keeps the copy of the
 * lowest-index mesh. The element and node order is therefore the same as stitching the list one
 * mesh after another onto meshes[0]; reporting id assignment depends on this order.
 * @param meshes meshes to stitch, in the order their elements must appear; must not be empty
 * @param left_boundary_id returns the id of the boundary of a given mesh that is stitched to the
 * mesh on its right
 * @param right_boundary_id returns the id of the boundary of a given mesh that is stitched to the
 * mesh on its left
 * @param clear_stitched_boundary_ids whether to clear the stitched boundary ids
 * @param verbose whether libMesh prints stitching information
 * @return the stitched mesh
 */
std::unique_ptr<ReplicatedMesh>
stitchMeshesPairwise(std::vector<std::unique_ptr<ReplicatedMesh>> meshes,
                     const std::function<BoundaryID(const MeshBase &)> & left_boundary_id,
                     const std::function<BoundaryID(const MeshBase &)> & right_boundary_id,
                     const bool clear_stitched_boundary_ids,
                     const bool verbose);
}
