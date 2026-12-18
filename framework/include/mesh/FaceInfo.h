//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "MooseTypes.h"
#include "ElemInfo.h"
#include "MooseError.h"

#include "libmesh/vector_value.h"
#include "libmesh/remote_elem.h"
#include "libmesh/elem_side_builder.h"

#include <map>
#include <set>
#include <memory>

class MooseMesh;
namespace libMesh
{
class Elem;
class Node;
}

/// This data structure is used to store geometric and variable related
/// metadata about each cell face in the mesh.  This info is used by face loops
/// (e.g. for finite volumes method numerical flux loop).  These objects can be
/// created and cached up front.  Since it only stores information that changes
/// when the mesh is modified it only needs an update whenever the mesh
/// changes.
class FaceInfo
{
public:
  FaceInfo(const ElemInfo * elem_info,
           unsigned int side,
           const dof_id_type id,
           libMesh::ElemSideBuilder & side_builder);

  /// This enum is used to indicate which side(s) of a face a particular
  /// variable is defined on.  This is important for certain BC-related finite
  /// volume calculations. Because of the way side-sets and variable
  /// block-restriction work in MOOSE, there may be boundary conditions applied
  /// to internal faces on the mesh where a variable is only active on one or
  /// even zero sides of the face.  For such faces, FV needs to know which
  /// sides (if any) to add BC residual contributions to.
  enum class VarFaceNeighbors
  {
    BOTH,
    NEITHER,
    ELEM,
    NEIGHBOR
  };

  /// Return the ID of the face
  dof_id_type id() const { return _id; }

  /// Returns the face area of face id
  Real faceArea() const { return _face_area; }

  /// Sets/gets the coordinate transformation factor (for e.g. rz, spherical
  /// coords) to be used for integration over faces.
  Real & faceCoord() { return _face_coord; }
  Real faceCoord() const { return _face_coord; }

  /// Returns the unit normal vector for the face oriented outward from the face's elem element.
  const Point & normal() const { return _normal; }

  /// Returns the coordinates of the face centroid.
  const Point & faceCentroid() const { return _face_centroid; }

  /// Returns the skewness-correction vector (vector between the approximate and real face
  /// centroids).
  Point skewnessCorrectionVector() const;

  ///@{
  /// Returns the elem and neighbor elements adjacent to the face.
  /// If a face is on a mesh boundary, the neighborPtr
  /// will return nullptr - the elem will never be null.
  const Elem & elem() const { return *(_elem_info->elem()); }
  const Elem * elemPtr() const { return _elem_info->elem(); }
  const Elem & neighbor() const;
  const Elem * neighborPtr() const { return _neighbor_info ? _neighbor_info->elem() : nullptr; }
  const ElemInfo * elemInfo() const { return _elem_info; }
  const ElemInfo * neighborInfo() const { return _neighbor_info; }
  ///@}

  /// Returns the element centroids of the elements on the elem and neighbor sides of the face.
  /// If no neighbor face is defined, a "ghost" neighbor centroid is calculated by
  /// reflecting/extrapolating from the elem centroid through the face centroid
  /// - i.e. the vector from the elem element centroid to the face centroid is
  /// doubled in length.  The tip of this new vector is the neighbor centroid.
  /// This is important for FV dirichlet BCs.
  const Point & elemCentroid() const { return _elem_info->centroid(); }

  const Point & neighborCentroid() const
  {
    mooseAssert(_neighbor_info, "No neighbor");
    return _periodic ? _periodic_neighbor_centroid : _neighbor_info->centroid();
  }
  ///@}

  ///@{
  /// Returns the elem and neighbor subdomain IDs. If no neighbor element exists, then
  /// an invalid ID is returned for the neighbor subdomain ID.
  SubdomainID elemSubdomainID() const { return _elem_info->subdomain_id(); }
  SubdomainID neighborSubdomainID() const;
  ///@}

  ///@{
  /// Returns the elem and neighbor centroids. If no neighbor element exists, then
  /// the maximum unsigned int is returned for the neighbor side ID.
  unsigned int elemSideID() const { return _elem_side_id; }
  unsigned int neighborSideID() const { return _neighbor_side_id; }
  ///@}

  /// Returns which side(s) the given variable-system number pair is defined on for this face.
  VarFaceNeighbors faceType(const std::pair<unsigned int, unsigned int> & var_sys) const;
  /// Mutably returns which side(s) the given variable-system number pair is defined on for this
  /// face.
  VarFaceNeighbors & faceType(const std::pair<unsigned int, unsigned int> & var_sys);

  /// Const getter for every associated boundary ID
  const std::set<BoundaryID> & boundaryIDs() const { return _boundary_ids; }

  /// Returns the set of boundary ids for all boundaries that include this face.
  std::set<BoundaryID> & boundaryIDs() { return _boundary_ids; }

  /// Return the element volume
  Real elemVolume() const { return _elem_info->volume(); }

  /// Return the neighbor volume
  Real neighborVolume() const;

  /// Return the geometric weighting factor
  Real gC() const { return _gc; }

  /**
   * @return the distance vector drawn from centroid C to N, or in terms of MOOSE implementation,
   * the distance vector obtained from subtracting the element centroid from the neighbor centroid
   */
  const Point & dCN() const { return _d_cn; }

  /**
   * @return the magnitude of the distance vector between centroids C and N, or in terms of MOOSE
   * implementation, the magnitude of the distance vector between neighbor and element centroids
   */
  Real dCNMag() const { return _d_cn_mag; }

  /**
   * @return the normalized (e.g. unit) distance vector drawn from centroid C to N, or in terms of
   * MOOSE implementation, the normalized (e.g. unit) distance vector obtained from subtracting the
   * element centroid from the neighbor centroid
   */
  const Point & eCN() const { return _e_cn; }

  /**
   * @return the ID of the processor that owns this object
   */
  processor_id_type processor_id() const { return _processor_id; }

  /**
   * Takes the ElemInfo of the neighbor cell and computes interpolation weights
   * together with other quantities used to generate spatial operators.
   */
  void computeInternalCoefficients(const ElemInfo * const neighbor_info);

  /**
   * Computes the interpolation weights and similar quantities with the assumption
   * that the face is on a boundary.
   */
  void computeBoundaryCoefficients();

  /**
   * Compute interpolation/gradient coefficients for a face whose neighbor lies across a
   * periodic boundary. The face is treated as an interior face, but the neighbor centroid is
   * replaced by its image on this side of the periodic pair.
   * @param neighbor_info        ElemInfo of the element on the far side of the pair
   * @param translated_centroid  neighbor centroid mapped back onto this side (x_N')
   * @param neighbor_side        side of the neighbor coinciding (after mapping) with this face
   */
  void computePeriodicCoefficients(const ElemInfo * neighbor_info,
                                   const Point & translated_centroid,
                                   unsigned int neighbor_side);

  /// Whether this face couples two elements across a periodic boundary
  bool isPeriodic() const { return _periodic; }

  /// image = physical + periodicOffset(); zero for non-periodic faces
  const RealVectorValue & periodicOffset() const { return _periodic_offset; }

  /// Periodic sideset ids this face was built from; deliberately NOT in boundaryIDs()
  const std::set<BoundaryID> & periodicBoundaryIDs() const { return _periodic_boundary_ids; }
  std::set<BoundaryID> & periodicBoundaryIDs() { return _periodic_boundary_ids; }

private:
  /// Getter for the face type for every stored variable.
  /// This will be a friend of MooseMesh to make sure we can only access it from there.
  std::vector<std::vector<VarFaceNeighbors>> & faceType() { return _face_types_by_var; }

  /// the elem and neighbor elems
  const ElemInfo * const _elem_info;
  const ElemInfo * _neighbor_info;

  const dof_id_type _id;

  Real _face_coord = 0;
  Point _normal;

  const processor_id_type _processor_id;

  /// the elem local side id
  const unsigned int _elem_side_id;
  unsigned int _neighbor_side_id;

  Real _face_area;
  Point _face_centroid;

  /// the distance vector between neighbor and element centroids
  Point _d_cn;
  Point _e_cn;

  /// the distance norm between neighbor and element centroids
  Real _d_cn_mag;

  /// Geometric weighting factor for face value interpolation
  Real _gc;

  /// A vector that provides the information about what face type this is for each variable. The first
  /// index is the system number; the second index of the key is the variable number within the
  /// system.
  std::vector<std::vector<VarFaceNeighbors>> _face_types_by_var;

  /// the set of boundary ids that this face is associated with
  std::set<BoundaryID> _boundary_ids;

  /// This function computes the coefficients/gradients across an assigned face info that
  /// has periodic boundaries.
  void computeCoefficientsFromNeighborCentroid(const Point & neighbor_centroid);

  /// Centroid of the neighbor element across a periodic boundary, translated by the
  /// periodic offset so that it lies adjacent to this face. Only meaningful if this
  /// face is on a periodic boundary
  Point _periodic_neighbor_centroid;

  /// Skewness-correction vector: the vector from the point where the line connecting
  /// the element and neighbor centroids intersects the face to the true face centroid.
  /// Zero on a perfectly orthogonal, non-skewed mesh
  Point _skewness_correction_vector;

  /// Translation vector that maps the periodic neighbor element from its actual
  /// location in the mesh to its image adjacent to this face. Zero if this face is
  /// not on a periodic boundary
  RealVectorValue _periodic_offset;

  /// IDs of the periodic boundaries that this face lies on. Empty if the face is not
  /// on a periodic boundary
  std::set<BoundaryID> _periodic_boundary_ids;

  /// Allows access to private members from moose mesh only
  friend MooseMesh;

public:
  /// Variable in face info to determine whether this face has periodic boundaries.
  bool _periodic = false;
};

inline const Elem &
FaceInfo::neighbor() const
{
  mooseAssert(_neighbor_info,
              "FaceInfo object 'const Elem & neighbor()' is called but neighbor element pointer "
              "is null. This occurs for faces at the domain boundary");
  return *(_neighbor_info->elem());
}

inline FaceInfo::VarFaceNeighbors
FaceInfo::faceType(const std::pair<unsigned int, unsigned int> & var_sys) const
{
  mooseAssert(var_sys.second < _face_types_by_var.size(), "System number out of bounds!");
  mooseAssert(var_sys.first < _face_types_by_var[var_sys.second].size(),
              "Variable number out of bounds!");
  return _face_types_by_var[var_sys.second][var_sys.first];
}

inline FaceInfo::VarFaceNeighbors &
FaceInfo::faceType(const std::pair<unsigned int, unsigned int> & var_sys)
{
  mooseAssert(var_sys.second < _face_types_by_var.size(), "System number out of bounds!");
  mooseAssert(var_sys.first < _face_types_by_var[var_sys.second].size(),
              "Variable number out of bounds!");
  return _face_types_by_var[var_sys.second][var_sys.first];
}

inline SubdomainID
FaceInfo::neighborSubdomainID() const
{
  return _neighbor_info ? _neighbor_info->subdomain_id() : Moose::INVALID_BLOCK_ID;
}

inline Real
FaceInfo::neighborVolume() const
{
  mooseAssert(_neighbor_info,
              "The neighbor is not defined on this faceInfo! A possible explanation is that the "
              "face is a (physical/processor) boundary face.");
  return _neighbor_info->volume();
}
