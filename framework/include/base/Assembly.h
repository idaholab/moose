//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "DenseMatrix.h"
#include "MooseArray.h"
#include "MooseTypes.h"
#include "MooseVariableFE.h"
#include "MoosePassKey.h"
#include "ArbitraryQuadrature.h"

#include "libmesh/dense_vector.h"
#include "libmesh/enum_quadrature_type.h"
#include "libmesh/fe_type.h"
#include "libmesh/point.h"
#include "libmesh/fe_base.h"
#include "libmesh/numeric_vector.h"
#include "libmesh/elem_side_builder.h"

#include <unordered_map>
#include <algorithm>

// libMesh forward declarations
namespace libMesh
{
class DofMap;
class CouplingMatrix;
class Elem;
template <typename>
class VectorValue;
typedef VectorValue<Real> RealVectorValue;
template <typename T>
class FEGenericBase;
typedef FEGenericBase<Real> FEBase;
typedef FEGenericBase<VectorValue<Real>> FEVectorBase;
class Node;
template <typename T>
class NumericVector;
template <typename T>
class SparseMatrix;
class StaticCondensation;
}

// MOOSE Forward Declares
class FaceInfo;
class MooseMesh;
class ArbitraryQuadrature;
class SystemBase;
class MooseVariableFieldBase;
class MooseVariableBase;
template <typename>
class MooseVariableFE;
class MooseVariableScalar;
typedef MooseVariableFE<Real> MooseVariable;
typedef MooseVariableFE<RealVectorValue> VectorMooseVariable;
typedef MooseVariableFE<RealEigenVector> ArrayMooseVariable;
class XFEMInterface;
class SubProblem;
class NodeFaceConstraint;

#ifdef MOOSE_KOKKOS_ENABLED
namespace Moose::Kokkos
{
class Assembly;
}
#endif

/// Computes a conversion multiplier for use when computing integraals for the
/// current coordinate system type.  This allows us to handle cases where we use RZ,
/// spherical, or other non-cartesian coordinate systems. The factor returned
/// by this function should generally be multiplied against all integration
/// terms.  Note that the computed factor is particular to a specific point on
/// the mesh.  The result is stored in the factor argument.  point is the point
/// at which to compute the factor.  point and factor can be either Point and
/// Real or ADPoint and ADReal.
template <typename P, typename C>
void coordTransformFactor(const SubProblem & s,
                          SubdomainID sub_id,
                          const P & point,
                          C & factor,
                          SubdomainID neighbor_sub_id = libMesh::Elem::invalid_subdomain_id);

template <typename P, typename C>
void coordTransformFactor(const MooseMesh & mesh,
                          SubdomainID sub_id,
                          const P & point,
                          C & factor,
                          SubdomainID neighbor_sub_id = libMesh::Elem::invalid_subdomain_id);

/**
 * Keeps track of stuff related to assembling
 *
 */
class Assembly
{
public:
  Assembly(SystemBase & sys, THREAD_ID tid);
  virtual ~Assembly();

  /**
   * Workaround for C++ compilers thinking they can't just cast a
   * const-reference-to-pointer to const-reference-to-const-pointer
   */
  template <typename T>
  static const T * const & constify_ref(T * const & inref)
  {
    const T * const * ptr = &inref;
    return *ptr;
  }

  /**
   * Get a reference to a pointer that will contain the current volume FE.
   * @param type The type of FE
   * @param dim The dimension of the current volume
   * @return A _reference_ to the pointer.  Make sure to store this as a reference!
   */
  const FEBase * const & getFE(FEType type, unsigned int dim) const
  {
    buildFE(type);
    return constify_ref(_fe[dim][type]);
  }

  /**
   * Get a reference to a pointer that will contain the current 'neighbor' FE.
   * @param type The type of FE
   * @param dim The dimension of the current volume
   * @return A _reference_ to the pointer.  Make sure to store this as a reference!
   */
  const FEBase * const & getFENeighbor(FEType type, unsigned int dim) const
  {
    buildNeighborFE(type);
    return constify_ref(_fe_neighbor[dim][type]);
  }

  /**
   * Get a reference to a pointer that will contain the current "face" FE.
   * @param type The type of FE
   * @param dim The dimension of the current face
   * @return A _reference_ to the pointer.  Make sure to store this as a reference!
   */
  const FEBase * const & getFEFace(FEType type, unsigned int dim) const
  {
    buildFaceFE(type);
    return constify_ref(_fe_face[dim][type]);
  }

  /**
   * Get a reference to a pointer that will contain the current "neighbor" FE.
   * @param type The type of FE
   * @param dim The dimension of the neighbor face
   * @return A _reference_ to the pointer.  Make sure to store this as a reference!
   */
  const FEBase * const & getFEFaceNeighbor(FEType type, unsigned int dim) const
  {
    buildFaceNeighborFE(type);
    return constify_ref(_fe_face_neighbor[dim][type]);
  }

  /**
   * Get a reference to a pointer that will contain the current volume FEVector.
   * @param type The type of FEVector
   * @param dim The dimension of the current volume
   * @return A _reference_ to the pointer.  Make sure to store this as a reference!
   */
  const FEVectorBase * const & getVectorFE(FEType type, unsigned int dim) const
  {
    buildVectorFE(type);
    return constify_ref(_vector_fe[dim][type]);
  }

  /**
   * GetVector a reference to a pointer that will contain the current 'neighbor' FE.
   * @param type The type of FE
   * @param dim The dimension of the current volume
   * @return A _reference_ to the pointer.  Make sure to store this as a reference!
   */
  const FEVectorBase * const & getVectorFENeighbor(FEType type, unsigned int dim) const
  {
    buildVectorNeighborFE(type);
    return constify_ref(_vector_fe_neighbor[dim][type]);
  }

  /**
   * GetVector a reference to a pointer that will contain the current "face" FE.
   * @param type The type of FE
   * @param dim The dimension of the current face
   * @return A _reference_ to the pointer.  Make sure to store this as a reference!
   */
  const FEVectorBase * const & getVectorFEFace(FEType type, unsigned int dim) const
  {
    buildVectorFaceFE(type);
    return constify_ref(_vector_fe_face[dim][type]);
  }

  /**
   * GetVector a reference to a pointer that will contain the current "neighbor" FE.
   * @param type The type of FE
   * @param dim The dimension of the neighbor face
   * @return A _reference_ to the pointer.  Make sure to store this as a reference!
   */
  const FEVectorBase * const & getVectorFEFaceNeighbor(FEType type, unsigned int dim) const
  {
    buildVectorFaceNeighborFE(type);
    return constify_ref(_vector_fe_face_neighbor[dim][type]);
  }

#ifdef MOOSE_KOKKOS_ENABLED
  /**
   * Key structure for APIs manipulating internal shape and quadrature data. Developers in blessed
   * classes may create keys using simple curly braces \p {} or may be more explicit and use \p
   * Assembly::InternalDataKey{}
   */
  using InternalDataKey = Moose::PassKey<Moose::Kokkos::Assembly>;
#endif

  /**
   * Returns the reference to the current quadrature being used
   * @return A _reference_ to the pointer.  Make sure to store this as a reference!
   */
  const libMesh::QBase * const & qRule() const { return constify_ref(_current_qrule); }

  /**
   * Returns the reference to the current quadrature being used
   * @return A _reference_ to the pointer.  Make sure to store this as a reference!
   */
  libMesh::QBase * const & writeableQRule() { return _current_qrule; }

#ifdef MOOSE_KOKKOS_ENABLED
  /**
   * Returns the pointer to the quadrature of specified block and dimension
   * @return A pointer.
   */
  libMesh::QBase * writeableQRule(unsigned int dim, SubdomainID block, InternalDataKey)
  {
    return qrules(dim, block).vol.get();
  }
#endif

  /**
   * Returns the reference to the quadrature points
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const MooseArray<Point> & qPoints() const { return _current_q_points; }

  /**
   * Returns the reference to the mortar segment element quadrature points
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const std::vector<Point> & qPointsMortar() const { return _fe_msm->get_xyz(); }

  /**
   * The current points in physical space where we have reinited through reinitAtPhysical()
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const MooseArray<Point> & physicalPoints() const { return _current_physical_points; }

  /**
   * Returns the reference to the transformed jacobian weights
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const MooseArray<Real> & JxW() const { return _current_JxW; }

  const MooseArray<ADReal> & adJxW() const
  {
    _need_ad_volume_map = true;
    return _ad_elem_map.JxW;
  }

  const MooseArray<ADReal> & adJxWFace() const
  {
    _need_ad_face_map = true;
    return _ad_JxW_face;
  }

  const MooseArray<ADReal> & adCurvatures() const;

  /**
   * Returns the reference to the coordinate transformation coefficients
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const MooseArray<Real> & coordTransformation() const { return _coord; }

  /**
   * Returns the reference to the coordinate transformation coefficients on the mortar segment mesh
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const MooseArray<Real> & mortarCoordTransformation() const { return _coord_msm; }

  /**
   * Returns the reference to the AD version of the coordinate transformation coefficients
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const MooseArray<ADReal> & adCoordTransformation() const;

  /**
   * Get the coordinate system type
   * @return A reference to the coordinate system type
   */
  const Moose::CoordinateSystemType & coordSystem() const { return _coord_type; }

  /**
   * Returns the reference to the current quadrature being used on a current face
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const libMesh::QBase * const & qRuleFace() const { return constify_ref(_current_qrule_face); }

  /**
   * Returns the reference to the current quadrature being used on a current face
   * @return A _reference_.  Make sure to store this as a reference!
   */
  libMesh::QBase * const & writeableQRuleFace() { return _current_qrule_face; }

#ifdef MOOSE_KOKKOS_ENABLED
  /**
   * Returns the pointer to the quadrature used on a face of specified block and dimension
   * @return A pointer.
   */
  libMesh::QBase * writeableQRuleFace(unsigned int dim, SubdomainID block, InternalDataKey)
  {
    return qrules(dim, block).face.get();
  }
#endif

  /**
   * Returns the reference to the current quadrature being used
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const MooseArray<Point> & qPointsFace() const { return _current_q_points_face; }

  /**
   * Returns the reference to the transformed jacobian weights on a current face
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const MooseArray<Real> & JxWFace() const { return _current_JxW_face; }

  /**
   * Returns the array of normals for quadrature points on a current side
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const MooseArray<Point> & normals() const { return _current_normals; }

  /***
   * Returns the array of normals for quadrature points on a current side
   */
  const std::vector<Eigen::Map<RealDIMValue>> & mappedNormals() const { return _mapped_normals; }

  /**
   * Returns the array of tangents for quadrature points on a current side
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const MooseArray<std::vector<Point>> & tangents() const { return _current_tangents; }

  /**
   * Number of extra element integers Assembly tracked
   */
  unsigned int numExtraElemIntegers() const { return _extra_elem_ids.size() - 1; }

  /**
   * Returns an integer ID of the current element given the index associated with the integer
   */
  const dof_id_type & extraElemID(unsigned int id) const
  {
    mooseAssert(id < _extra_elem_ids.size(), "An invalid extra element integer id");
    return _extra_elem_ids[id];
  }

  /**
   * Returns an integer ID of the current element given the index associated with the integer
   */
  const dof_id_type & extraElemIDNeighbor(unsigned int id) const
  {
    mooseAssert(id < _neighbor_extra_elem_ids.size(), "An invalid extra element integer id");
    return _neighbor_extra_elem_ids[id];
  }

  const MooseArray<ADPoint> & adNormals() const
  {
    _need_ad_face_map = true;
    return _ad_normals;
  }

  const MooseArray<ADPoint> & adQPoints() const
  {
    _calculate_xyz = true;
    _need_ad_volume_map = true;
    return _ad_elem_map.q_points;
  }

  const MooseArray<ADPoint> & adQPointsFace() const
  {
    _calculate_face_xyz = true;
    _need_ad_face_map = true;
    return _ad_q_points_face;
  }

  template <bool is_ad>
  const MooseArray<Moose::GenericType<Point, is_ad>> & genericQPoints() const;

  /**
   * Return the current element
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const Elem * const & elem() const { return _current_elem; }

  /**
   * Return the current subdomain ID
   */
  const SubdomainID & currentSubdomainID() const { return _current_subdomain_id; }

  /**
   * set the current subdomain ID
   */
  void setCurrentSubdomainID(SubdomainID i) { _current_subdomain_id = i; }

  /**
   * Return the current boundary ID
   */
  const BoundaryID & currentBoundaryID() const { return _current_boundary_id; }

  /**
   * set the current boundary ID
   */
  void setCurrentBoundaryID(BoundaryID i) { _current_boundary_id = i; }

  /**
   * Returns the reference to the current element volume
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const Real & elemVolume() const { return _current_elem_volume; }

  /**
   * Returns the current side
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const unsigned int & side() const { return _current_side; }

  /**
   * Returns the current neighboring side
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const unsigned int & neighborSide() const { return _current_neighbor_side; }

  /**
   * Returns the side element
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const Elem * const & sideElem() const { return _current_side_elem; }

  /**
   * Returns the reference to the volume of current side element
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const Real & sideElemVolume() const { return _current_side_volume; }

  /**
   * Return the neighbor element
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const Elem * const & neighbor() const { return _current_neighbor_elem; }

  /**
   * Return the lower dimensional element
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const Elem * const & lowerDElem() const { return _current_lower_d_elem; }

  /**
   * Return the neighboring lower dimensional element
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const Elem * const & neighborLowerDElem() const { return _current_neighbor_lower_d_elem; }

  /*
   * @return The current lower-dimensional element volume
   */
  const Real & lowerDElemVolume() const;

  /*
   * @return The current neighbor lower-dimensional element volume
   */
  const Real & neighborLowerDElemVolume() const;

  /**
   * Return the current subdomain ID
   */
  const SubdomainID & currentNeighborSubdomainID() const { return _current_neighbor_subdomain_id; }

  /**
   * set the current subdomain ID
   */
  void setCurrentNeighborSubdomainID(SubdomainID i) { _current_neighbor_subdomain_id = i; }

  /**
   * Returns the reference to the current neighbor volume
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const Real & neighborVolume()
  {
    _need_neighbor_elem_volume = true;
    return _current_neighbor_volume;
  }

  /**
   * Returns the reference to the current quadrature being used on a current neighbor
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const libMesh::QBase * const & qRuleNeighbor() const
  {
    return constify_ref(_current_qrule_neighbor);
  }

  /**
   * Returns the reference to the current quadrature being used on a current neighbor
   * @return A _reference_.  Make sure to store this as a reference!
   */
  libMesh::QBase * const & writeableQRuleNeighbor() { return _current_qrule_neighbor; }

  /**
   * Returns the reference to the transformed jacobian weights on a current face
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const MooseArray<Real> & JxWNeighbor() const;

  /**
   * Returns the reference to the current quadrature points being used on the neighbor face
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const MooseArray<Point> & qPointsFaceNeighbor() const { return _current_q_points_face_neighbor; }

  /**
   * Returns the reference to the node
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const Node * const & node() const { return _current_node; }

  /**
   * Returns the reference to the neighboring node
   * @return A _reference_.  Make sure to store this as a reference!
   */
  const Node * const & nodeNeighbor() const { return _current_neighbor_node; }

  /**
   * Creates block-specific volume, face and arbitrary qrules based on the
   * orders and the flag of whether or not to allow negative qweights passed in.
   * Any quadrature rules specified using this function override those created
   * via in the non-block-specific/global createQRules function. order is used
   * for arbitrary volume quadrature rules, while volume_order and face_order
   * are for elem and face quadrature respectively.
   */
  void createQRules(QuadratureType type,
                    Order order,
                    Order volume_order,
                    Order face_order,
                    SubdomainID block,
                    bool allow_negative_qweights = true);

  /**
   * Increases the element/volume quadrature order for the specified mesh
   * block if and only if the current volume quadrature order is lower.  This
   * works exactly like the bumpAllQRuleOrder function, except it only
   * affects the volume quadrature rule (not face quadrature).
   */
  void bumpVolumeQRuleOrder(Order volume_order, SubdomainID block);

  /**
   * Increases the element/volume and face/area quadrature orders for the specified mesh
   * block if and only if the current volume or face quadrature order is lower.  This
   * can only cause the quadrature level to increase.  If order is
   * lower than or equal to the current volume+face quadrature rule order,
   * then nothing is done (i.e. this function is idempotent).
   */
  void bumpAllQRuleOrder(Order order, SubdomainID block);

  /**
   * Set the qrule to be used for volume integration.
   *
   * Note: This is normally set internally, only use if you know what you are doing!
   *
   * @param qrule The qrule you want to set
   * @param dim The spatial dimension of the qrule
   */
  void setVolumeQRule(libMesh::QBase * qrule, unsigned int dim);

  /**
   * Set the qrule to be used for face integration.
   *
   * Note: This is normally set internally, only use if you know what you are doing!
   *
   * @param qrule The qrule you want to set
   * @param dim The spatial dimension of the qrule
   */
  void setFaceQRule(libMesh::QBase * qrule, unsigned int dim);

  /**
   * Specifies a custom qrule for integration on mortar segment mesh
   *
   * Used to properly integrate QUAD face elements using quadrature on TRI mortar segment elements.
   * For example, to exactly integrate a FIRST order QUAD element, SECOND order quadrature on TRI
   * mortar segments is needed.
   */
  void setMortarQRule(Order order);

  /**
   * Indicates that dual shape functions are used for mortar constraint
   */
  void activateDual() { _need_dual = true; }

  /**
   * Indicates whether dual shape functions are used (computation is now repeated on each element
   * so expense of computing dual shape functions is no longer trivial)
   */
  bool needDual() const { return _need_dual; }

  /**
   * Set the cached quadrature rules to nullptr
   */
  void clearCachedQRules();

private:
  /**
   * Set the qrule to be used for lower dimensional integration.
   *
   * @param qrule The qrule you want to set
   * @param dim The spatial dimension of the qrule
   */
  void setLowerQRule(libMesh::QBase * qrule, unsigned int dim);

public:
  /**
   * Set the qrule to be used for neighbor integration.
   *
   * Note: This is normally set internally, only use if you know what you are doing!
   *
   * @param qrule The qrule you want to set
   * @param dim The spatial dimension of the qrule
   */
  void setNeighborQRule(libMesh::QBase * qrule, unsigned int dim);

  /**
   * Reinitialize objects (JxW, q_points, ...) for an elements
   *
   * @param elem The element we want to reinitialize on
   */
  void reinit(const Elem * elem);

  /**
   * Set the volumetric quadrature rule based on the provided element
   */
  void setVolumeQRule(const Elem * elem);

  /**
   * Reinitialize FE data for the given element on the given side, optionally
   * with a given set of reference points
   */
  void reinitElemFaceRef(const Elem * elem,
                         unsigned int elem_side,
                         Real tolerance,
                         const std::vector<Point> * const pts = nullptr,
                         const std::vector<Real> * const weights = nullptr);

  /**
   * Reinitialize FE data for the given neighbor_element on the given side with a given set of
   * reference points
   */
  void reinitNeighborFaceRef(const Elem * neighbor_elem,
                             unsigned int neighbor_side,
                             Real tolerance,
                             const std::vector<Point> * const pts,
                             const std::vector<Real> * const weights = nullptr);

  /**
   * Reinitialize FE data for a neighbor element that is itself the face, i.e. a surface element
   * without an interior parent, with a given set of reference points on that element
   */
  void reinitNeighborSurfaceElemRef(const Elem * neighbor_elem, const std::vector<Point> & pts);

  /**
   * Reinitialize dual basis coefficients based on a customized quadrature rule. With AD points and
   * weights, the coefficients also carry the displacement derivatives of the points and weights;
   * their values are the Real coefficients.
   * @param elem The secondary lower-dimensional face element
   * @param pts Quadrature points in the reference coordinates of \p elem
   * @param JxW Integration weights over all mortar segments on \p elem
   * @param lm_inactive Whether all Lagrange multiplier dofs of \p elem are set to zero
   */
  void reinitDual(const Elem * elem,
                  const std::vector<Point> & pts,
                  const std::vector<Real> & JxW,
                  bool lm_inactive)
  {
    reinitDualImpl<false>(elem, pts, JxW, lm_inactive);
  }
  void reinitDual(const Elem * elem,
                  const std::vector<ADPoint> & pts,
                  const std::vector<ADReal> & JxW,
                  bool lm_inactive)
  {
    reinitDualImpl<true>(elem, pts, JxW, lm_inactive);
  }

  /**
   * Reinitialize FE data for a lower dimenesional element with a given set of reference points
   */
  void reinitLowerDElem(const Elem * elem,
                        const std::vector<Point> * const pts = nullptr,
                        const std::vector<Real> * const weights = nullptr);

  /**
   * reinitialize a neighboring lower dimensional element
   */
  void reinitNeighborLowerDElem(const Elem * elem);

  /**
   * reinitialize a mortar segment mesh element in order to get a proper JxW
   */
  void reinitMortarElem(const Elem * elem);

  /**
   * Returns a reference to JxW for mortar segment elements
   */
  const std::vector<Real> & jxWMortar() const { return *_JxW_msm; }

  /**
   * Returns a reference to the quadrature rule for the mortar segments
   */
  const libMesh::QBase * const & qRuleMortar() const { return constify_ref(_qrule_msm); }

private:
  /**
   * compute AD things on an element face
   */
  void computeADFace(const Elem & elem, const unsigned int side);

public:
  /**
   * Reinitialize the assembly data at specific physical point in the given element.
   */
  void reinitAtPhysical(const Elem * elem, const std::vector<Point> & physical_points);

  /**
   * Reinitialize the assembly data at specific points in the reference element.
   */
  void reinit(const Elem * elem, const std::vector<Point> & reference_points);

  /**
   * Set the face quadrature rule based on the provided element and side
   */
  void setFaceQRule(const Elem * const elem, const unsigned int side);

  /**
   * Reinitialize the assembly data on an side of an element
   */
  void reinit(const Elem * elem, unsigned int side);

  /**
   * Reinitialize the assembly data on the side of a element at the custom reference points
   */
  void reinit(const Elem * elem, unsigned int side, const std::vector<Point> & reference_points);

  void reinitFVFace(const FaceInfo & fi);

  /**
   * Reinitialize an element and its neighbor along a particular side.
   *
   * @param elem Element being reinitialized
   * @param side Side of the element
   * @param neighbor Neighbor facing the element on the side 'side'
   * @param neighbor_side The side id on the neighboring element.
   * @param neighbor_reference_points Optional argument specifying the neighbor reference points. If
   * not passed, then neighbor reference points will be determined by doing an inverse map based on
   * the physical location of the \p elem quadrature points
   */
  void reinitElemAndNeighbor(const Elem * elem,
                             unsigned int side,
                             const Elem * neighbor,
                             unsigned int neighbor_side,
                             const std::vector<Point> * neighbor_reference_points = nullptr);

  /**
   * Reinitializes the neighbor at the physical coordinates on neighbor side given.
   */
  void reinitNeighborAtPhysical(const Elem * neighbor,
                                unsigned int neighbor_side,
                                const std::vector<Point> & physical_points);

  /**
   * Reinitializes the neighbor at the physical coordinates within element given.
   */
  void reinitNeighborAtPhysical(const Elem * neighbor, const std::vector<Point> & physical_points);

  /**
   * Reinitializes the neighbor side using reference coordinates.
   */
  void reinitNeighbor(const Elem * neighbor, const std::vector<Point> & reference_points);

  /**
   * Reinitialize assembly data for a node
   */
  void reinit(const Node * node);

  /**
   * Initialize the Assembly object and set the CouplingMatrix for use throughout.
   */
  void init(const libMesh::CouplingMatrix * cm);

  /// Create pair of variables requiring nonlocal jacobian contributions
  void initNonlocalCoupling();

  /// Sizes and zeroes the Jacobian blocks used for the current element
  void prepareJacobianBlock();

  /// Sizes and zeroes the residual for the current element
  void prepareResidual();

  void prepare();
  void prepareNonlocal();

  /**
   * Used for preparing the dense residual and jacobian blocks for one particular variable.
   *
   * @param var The variable that needs to have its datastructures prepared
   */
  void prepareVariable(MooseVariableFieldBase * var);
  void prepareVariableNonlocal(MooseVariableFieldBase * var);
  void prepareNeighbor();

  /**
   * Prepare the Jacobians and residuals for a lower dimensional element. This method may be called
   * when performing mortar finite element simulations
   */
  void prepareLowerD();

  void prepareBlock(unsigned int ivar, unsigned jvar, const std::vector<dof_id_type> & dof_indices);
  void prepareBlockNonlocal(unsigned int ivar,
                            unsigned jvar,
                            const std::vector<dof_id_type> & idof_indices,
                            const std::vector<dof_id_type> & jdof_indices);
  void prepareScalar();
  void prepareOffDiagScalar();

  template <typename T>
  void copyShapes(MooseVariableField<T> & v);
  void copyShapes(unsigned int var);

  template <typename T>
  void copyFaceShapes(MooseVariableField<T> & v);
  void copyFaceShapes(unsigned int var);

  template <typename T>
  void copyNeighborShapes(MooseVariableField<T> & v);
  void copyNeighborShapes(unsigned int var);

  /**
   * Key structure for APIs manipulating global vectors/matrices. Developers in blessed classes may
   * create keys using simple curly braces \p {} or may be more explicit and use \p
   * Assembly::GlobalDataKey{}
   */
  class GlobalDataKey
  {
    // Blessed classes
    friend class Assembly;
    friend class SubProblem;
    friend class FEProblemBase;
    friend class DisplacedProblem;
    friend class ComputeMortarFunctor;
    friend class NonlinearSystemBase;
    GlobalDataKey() {}
    GlobalDataKey(const GlobalDataKey &) {}
  };

  /**
   * Key structure for APIs adding/caching local element residuals/Jacobians. Developers in blessed
   * classes may create keys using simple curly braces \p {} or may be more explicit and use \p
   * Assembly::LocalDataKey{}
   */
  class LocalDataKey
  {
    // Blessed classes
    friend class Assembly;
    friend class TaggingInterface;
    LocalDataKey() {}
    LocalDataKey(const LocalDataKey &) {}
  };

  /**
   * Add local residuals of all field variables for a set of tags onto the global residual vectors
   * associated with the tags.
   */
  void addResidual(GlobalDataKey, const std::vector<VectorTag> & vector_tags);
  /**
   * Add local neighbor residuals of all field variables for a set of tags onto the global residual
   * vectors associated with the tags.
   */
  void addResidualNeighbor(GlobalDataKey, const std::vector<VectorTag> & vector_tags);
  /**
   * Add local neighbor residuals of all field variables for a set of tags onto the global residual
   * vectors associated with the tags.
   */
  void addResidualLower(GlobalDataKey, const std::vector<VectorTag> & vector_tags);

  /**
   * Add residuals of all scalar variables for a set of tags onto the global residual vectors
   * associated with the tags.
   */
  void addResidualScalar(GlobalDataKey, const std::vector<VectorTag> & vector_tags);

  /**
   * Takes the values that are currently in _sub_Re of all field variables and appends them to
   * the cached values.
   */
  void cacheResidual(GlobalDataKey, const std::vector<VectorTag> & tags);

  /**
   * Takes the values that are currently in _sub_Rn of all field variables and appends them to
   * the cached values.
   */
  void cacheResidualNeighbor(GlobalDataKey, const std::vector<VectorTag> & tags);

  /**
   * Takes the values that are currently in _sub_Rl and appends them to the cached values.
   */
  void cacheResidualLower(GlobalDataKey, const std::vector<VectorTag> & tags);

  /**
   * Pushes all cached residuals to the global residual vectors associated with each tag.
   *
   * Note that this will also clear the cache.
   */
  void addCachedResiduals(GlobalDataKey, const std::vector<VectorTag> & tags);

  /**
   * Clears all of the residuals in _cached_residual_rows and _cached_residual_values
   *
   * This method is designed specifically for use after calling
   * FEProblemBase::addCachedResidualDirectly() and DisplacedProblem::addCachedResidualDirectly() to
   * ensure that we don't have any extra residuals hanging around that we didn't have the vectors
   * for
   */
  void clearCachedResiduals(GlobalDataKey);

  /**
   * Adds the values that have been cached by calling cacheResidual(), cacheResidualNeighbor(),
   * and/or cacheResidualLower() to a user-defined residual (that is, not necessarily the vector
   * that vector_tag points to)
   *
   * Note that this will also clear the cache.
   */
  void addCachedResidualDirectly(NumericVector<Number> & residual,
                                 GlobalDataKey,
                                 const VectorTag & vector_tag);

  /**
   * Sets local residuals of all field variables to the global residual vector for a tag.
   */
  void setResidual(NumericVector<Number> & residual, GlobalDataKey, const VectorTag & vector_tag);

  /**
   * Sets local neighbor residuals of all field variables to the global residual vector for a tag.
   */
  void setResidualNeighbor(NumericVector<Number> & residual,
                           GlobalDataKey,
                           const VectorTag & vector_tag);

  /**
   * Adds all local Jacobian to the global Jacobian matrices.
   */
  void addJacobian(GlobalDataKey);

  /**
   * Adds non-local Jacobian to the global Jacobian matrices.
   */
  void addJacobianNonlocal(GlobalDataKey);

  /**
   * Add ElementNeighbor, NeighborElement, and NeighborNeighbor portions of the Jacobian for compute
   * objects like DGKernels
   */
  void addJacobianNeighbor(GlobalDataKey);

  /**
   * Add Jacobians for pairs of scalar variables into the global Jacobian matrices.
   */
  void addJacobianScalar(GlobalDataKey);

  /**
   * Add Jacobians for a scalar variables with all other field variables into the global Jacobian
   * matrices.
   */
  void addJacobianOffDiagScalar(unsigned int ivar, GlobalDataKey);

  /**
   * Adds element matrix for ivar rows and jvar columns to the global Jacobian matrix.
   */
  void addJacobianBlock(libMesh::SparseMatrix<Number> & jacobian,
                        unsigned int ivar,
                        unsigned int jvar,
                        const libMesh::DofMap & dof_map,
                        std::vector<dof_id_type> & dof_indices,
                        GlobalDataKey,
                        TagID tag);

  /**
   * Add element matrix for ivar rows and jvar columns to the global Jacobian matrix for given
   * tags.
   */
  void addJacobianBlockTags(libMesh::SparseMatrix<Number> & jacobian,
                            unsigned int ivar,
                            unsigned int jvar,
                            const libMesh::DofMap & dof_map,
                            std::vector<dof_id_type> & dof_indices,
                            GlobalDataKey,
                            const std::set<TagID> & tags);

  /**
   * Adds non-local element matrix for ivar rows and jvar columns to the global Jacobian matrix.
   */
  void addJacobianBlockNonlocal(libMesh::SparseMatrix<Number> & jacobian,
                                unsigned int ivar,
                                unsigned int jvar,
                                const libMesh::DofMap & dof_map,
                                const std::vector<dof_id_type> & idof_indices,
                                const std::vector<dof_id_type> & jdof_indices,
                                GlobalDataKey,
                                TagID tag);

  /**
   * Adds non-local element matrix for ivar rows and jvar columns to the global Jacobian matrix.
   */
  void addJacobianBlockNonlocalTags(libMesh::SparseMatrix<Number> & jacobian,
                                    unsigned int ivar,
                                    unsigned int jvar,
                                    const libMesh::DofMap & dof_map,
                                    const std::vector<dof_id_type> & idof_indices,
                                    const std::vector<dof_id_type> & jdof_indices,
                                    GlobalDataKey,
                                    const std::set<TagID> & tags);

  /**
   * Add *all* portions of the Jacobian except PrimaryPrimary, e.g. LowerLower, LowerSecondary,
   * LowerPrimary, SecondaryLower, SecondarySecondary, SecondaryPrimary, PrimaryLower,
   * PrimarySecondary, for mortar-like objects. Primary indicates the interior parent element on the
   * primary side of the mortar interface. Secondary indicates the neighbor of the interior parent
   * element. Lower denotes the lower-dimensional element living on the primary side of the mortar
   * interface.
   */
  void addJacobianNeighborLowerD(GlobalDataKey);

  /**
   * Add portions of the Jacobian of LowerLower, LowerSecondary, and SecondaryLower for
   * boundary conditions. Secondary indicates the boundary element. Lower denotes the
   * lower-dimensional element living on the boundary side.
   */
  void addJacobianLowerD(GlobalDataKey);

  /**
   * Cache *all* portions of the Jacobian, e.g. LowerLower, LowerSecondary, LowerPrimary,
   * SecondaryLower, SecondarySecondary, SecondaryPrimary, PrimaryLower, PrimarySecondary,
   * PrimaryPrimary for mortar-like objects. Primary indicates the interior parent element on the
   * primary side of the mortar interface. Secondary indicates the interior parent element on the
   * secondary side of the interface. Lower denotes the lower-dimensional element living on the
   * secondary side of the mortar interface; it's the boundary face of the \p Secondary element.
   */
  void cacheJacobianMortar(GlobalDataKey);

  /**
   * Adds three neighboring element matrices for ivar rows and jvar columns to the global Jacobian
   * matrix.
   */
  void addJacobianNeighbor(libMesh::SparseMatrix<Number> & jacobian,
                           unsigned int ivar,
                           unsigned int jvar,
                           const libMesh::DofMap & dof_map,
                           std::vector<dof_id_type> & dof_indices,
                           std::vector<dof_id_type> & neighbor_dof_indices,
                           GlobalDataKey,
                           TagID tag);

  /**
   * Adds three neighboring element matrices for ivar rows and jvar columns to the global Jacobian
   * matrix.
   */
  void addJacobianNeighborTags(libMesh::SparseMatrix<Number> & jacobian,
                               unsigned int ivar,
                               unsigned int jvar,
                               const libMesh::DofMap & dof_map,
                               std::vector<dof_id_type> & dof_indices,
                               std::vector<dof_id_type> & neighbor_dof_indices,
                               GlobalDataKey,
                               const std::set<TagID> & tags);

  /**
   * Takes the values that are currently in _sub_Kee and appends them to the cached values.
   */
  void cacheJacobian(GlobalDataKey);

  /**
   * Takes the values that are currently in _sub_Keg and appends them to the cached values.
   */
  void cacheJacobianNonlocal(GlobalDataKey);

  /**
   * Takes the values that are currently in the neighbor Dense Matrices and appends them to the
   * cached values.
   */
  void cacheJacobianNeighbor(GlobalDataKey);

  /**
   * Adds the values that have been cached by calling cacheJacobian() and or cacheJacobianNeighbor()
   * to the jacobian matrix.
   *
   * Note that this will also clear the cache.
   */
  void addCachedJacobian(GlobalDataKey);

  /**
   * Sets previously-cached Jacobian values via SparseMatrix::set() calls.
   */
  void setCachedJacobian(GlobalDataKey);

  /**
   * Zero out previously-cached Jacobian rows.
   */
  void zeroCachedJacobian(GlobalDataKey);

  /**
   * Get local residual block for a variable and a tag. Only blessed framework classes may call this
   * API by creating the requisiste \p LocalDataKey class
   */
  DenseVector<Number> & residualBlock(unsigned int var_num, LocalDataKey, TagID tag_id)
  {
    return _sub_Re[tag_id][var_num];
  }

  /**
   * Get local neighbor residual block for a variable and a tag. Only blessed framework classes may
   * call this API by creating the requisiste \p LocalDataKey class
   */
  DenseVector<Number> & residualBlockNeighbor(unsigned int var_num, LocalDataKey, TagID tag_id)
  {
    return _sub_Rn[tag_id][var_num];
  }

  /**
   * Get residual block for lower. Only blessed framework classes may call this API by creating the
   * requisiste \p LocalDataKey class
   */
  DenseVector<Number> & residualBlockLower(unsigned int var_num, LocalDataKey, TagID tag_id)
  {
    return _sub_Rl[tag_id][var_num];
  }

  /**
   * Get local Jacobian block for a pair of variables and a tag. Only blessed framework classes may
   * call this API by creating the requisiste \p LocalDataKey class
   */
  DenseMatrix<Number> & jacobianBlock(unsigned int ivar, unsigned int jvar, LocalDataKey, TagID tag)
  {
    jacobianBlockUsed(tag, ivar, jvar, true);
    return _sub_Kee[tag][ivar][_block_diagonal_matrix ? 0 : jvar];
  }

  /**
   * Get local Jacobian block from non-local contribution for a pair of variables and a tag. Only
   * blessed framework classes may call this API by creating the requisiste \p LocalDataKey class
   */
  DenseMatrix<Number> &
  jacobianBlockNonlocal(unsigned int ivar, unsigned int jvar, LocalDataKey, TagID tag)
  {
    jacobianBlockNonlocalUsed(tag, ivar, jvar, true);
    return _sub_Keg[tag][ivar][_block_diagonal_matrix ? 0 : jvar];
  }

  /**
   * Get local Jacobian block of a DG Jacobian type for a pair of variables and a tag. Only blessed
   * framework classes may call this API by creating the requisiste \p LocalDataKey class
   */
  DenseMatrix<Number> & jacobianBlockNeighbor(
      Moose::DGJacobianType type, unsigned int ivar, unsigned int jvar, LocalDataKey, TagID tag);

  /**
   * Returns the jacobian block for the given mortar Jacobian type. This jacobian block can involve
   * degrees of freedom from the secondary side interior parent, the primary side
   * interior parent, or the lower-dimensional element (located on the secondary
   * side). Only blessed framework classes may call this API by creating the requisiste \p
   * LocalDataKey class
   */
  DenseMatrix<Number> & jacobianBlockMortar(Moose::ConstraintJacobianType type,
                                            unsigned int ivar,
                                            unsigned int jvar,
                                            LocalDataKey,
                                            TagID tag);

  /**
   * Lets an external class cache residual at a set of nodes. Only blessed framework classes may
   * call this API by creating the requisiste \p LocalDataKey class
   */
  void cacheResidualNodes(const DenseVector<Number> & res,
                          const std::vector<dof_id_type> & dof_index,
                          LocalDataKey,
                          TagID tag);

  /**
   * Caches the Jacobian entry 'value', to eventually be
   * added/set in the (i,j) location of the matrix.
   *
   * We use numeric_index_type for the index arrays (rather than
   * dof_id_type) since that is what the SparseMatrix interface uses,
   * but at the time of this writing, those two types are equivalent.
   *
   * Only blessed framework classes may call this API by creating the requisiste \p LocalDataKey
   * class
   */
  void
  cacheJacobian(numeric_index_type i, numeric_index_type j, Real value, LocalDataKey, TagID tag);

  /**
   * Caches the Jacobian entry 'value', to eventually be
   * added/set in the (i,j) location of the matrices in corresponding to \p tags.
   *
   * We use numeric_index_type for the index arrays (rather than
   * dof_id_type) since that is what the SparseMatrix interface uses,
   * but at the time of this writing, those two types are equivalent.
   *
   * Only blessed framework classes may call this API by creating the requisiste \p LocalDataKey
   * class
   */
  void cacheJacobian(numeric_index_type i,
                     numeric_index_type j,
                     Real value,
                     LocalDataKey,
                     const std::set<TagID> & tags);

  /**
   * Cache a local Jacobian block with the provided rows (\p idof_indices) and columns (\p
   * jdof_indices) for eventual accumulation into the global matrices specified by \p tags. The \p
   * scaling_factor will be applied before caching. The input block is left unchanged; any
   * constraints and scaling are applied to Assembly's work matrix. Only blessed framework classes
   * may call this API by creating the requisite \p LocalDataKey class.
   */
  void cacheJacobianBlock(const DenseMatrix<Number> & jac_block,
                          const std::vector<dof_id_type> & idof_indices,
                          const std::vector<dof_id_type> & jdof_indices,
                          Real scaling_factor,
                          LocalDataKey,
                          const std::set<TagID> & tags);

  /**
   * Process the supplied residual values. This is a mirror of of the non-templated version of \p
   * addResiduals except that it's meant for \emph only processing residuals (and not their
   * derivatives/Jacobian). We supply this API such that residual objects that leverage the AD
   * version of this method when computing the Jacobian (or residual + Jacobian) can mirror the same
   * behavior when doing pure residual evaluations, such as when evaluating linear residuals during
   * (P)JFNK. This method will call \p constrain_element_vector on the supplied residuals. Only
   * blessed framework classes may call this API by creating the requisiste \p LocalDataKey class
   */
  template <typename Residuals, typename Indices>
  void cacheResiduals(const Residuals & residuals,
                      const Indices & row_indices,
                      Real scaling_factor,
                      LocalDataKey,
                      const std::set<TagID> & vector_tags);

  /**
   * Process the \p derivatives() data of a vector of \p ADReals. This
   * method simply caches the derivative values for the corresponding column indices for the
   * provided \p matrix_tags. Note that this overload will call \p DofMap::constrain_element_matrix.
   * Only blessed framework classes may call this API by creating the requisiste \p LocalDataKey
   * class
   */
  template <typename Residuals, typename Indices>
  void cacheJacobian(const Residuals & residuals,
                     const Indices & row_indices,
                     Real scaling_factor,
                     LocalDataKey,
                     const std::set<TagID> & matrix_tags);

  /**
   * Process the supplied residual values. This is a mirror of of the non-templated version of \p
   * addResiduals except that it's meant for \emph only processing residuals (and not their
   * derivatives/Jacobian). We supply this API such that residual objects that leverage the AD
   * version of this method when computing the Jacobian (or residual + Jacobian) can mirror the same
   * behavior when doing pure residual evaluations, such as when evaluating linear residuals during
   * (P)JFNK. This method will \emph not call \p constrain_element_vector on the supplied residuals.
   * Only blessed framework classes may call this API by creating the requisiste \p LocalDataKey
   * class
   */
  template <typename Residuals, typename Indices>
  void cacheResidualsWithoutConstraints(const Residuals & residuals,
                                        const Indices & row_indices,
                                        Real scaling_factor,
                                        LocalDataKey,
                                        const std::set<TagID> & vector_tags);

  /**
   * Process the \p derivatives() data of a vector of \p ADReals. This
   * method simply caches the derivative values for the corresponding column indices for the
   * provided \p matrix_tags. Note that this overload will \emph not call \p
   * DofMap::constrain_element_matrix. Only blessed framework classes may call this API by creating
   * the requisiste \p LocalDataKey class
   */
  template <typename Residuals, typename Indices>
  void cacheJacobianWithoutConstraints(const Residuals & residuals,
                                       const Indices & row_indices,
                                       Real scaling_factor,
                                       LocalDataKey,
                                       const std::set<TagID> & matrix_tags);

  std::vector<std::pair<MooseVariableFieldBase *, MooseVariableFieldBase *>> & couplingEntries()
  {
    return _cm_ff_entry;
  }
  const std::vector<std::pair<MooseVariableFieldBase *, MooseVariableFieldBase *>> &
  couplingEntries() const
  {
    return _cm_ff_entry;
  }
  std::vector<std::pair<MooseVariableFieldBase *, MooseVariableFieldBase *>> &
  nonlocalCouplingEntries()
  {
    return _cm_nonlocal_entry;
  }
  const std::vector<std::pair<MooseVariableFieldBase *, MooseVariableScalar *>> &
  fieldScalarCouplingEntries() const
  {
    return _cm_fs_entry;
  }
  const std::vector<std::pair<MooseVariableScalar *, MooseVariableFieldBase *>> &
  scalarFieldCouplingEntries() const
  {
    return _cm_sf_entry;
  }

  // Read-only references
  const VariablePhiValue & phi() const { return _phi; }
  template <typename T>
  const ADTemplateVariablePhiGradient<T> & adGradPhi(const MooseVariableFE<T> & v) const
  {
    _need_ad_grad_phi = true;
    return _ad_grad_phi_data.at(v.feType());
  }
  const VariablePhiValue & phi(const MooseVariableField<Real> &) const { return _phi; }
  const VariablePhiGradient & gradPhi() const { return _grad_phi; }
  const VariablePhiGradient & gradPhi(const MooseVariableField<Real> &) const { return _grad_phi; }
  const VariablePhiSecond & secondPhi() const { return _second_phi; }
  const VariablePhiSecond & secondPhi(const MooseVariableField<Real> &) const
  {
    return _second_phi;
  }

  const VariablePhiValue & phiFace() const { return _phi_face; }
  const VariablePhiValue & phiFace(const MooseVariableField<Real> &) const { return _phi_face; }
  const VariablePhiGradient & gradPhiFace() const { return _grad_phi_face; }
  const VariablePhiGradient & gradPhiFace(const MooseVariableField<Real> &) const
  {
    return _grad_phi_face;
  }
  const VariablePhiSecond & secondPhiFace(const MooseVariableField<Real> &) const
  {
    return _second_phi_face;
  }

  const VariablePhiValue & phiNeighbor(const MooseVariableField<Real> &) const
  {
    return _phi_neighbor;
  }
  const VariablePhiGradient & gradPhiNeighbor(const MooseVariableField<Real> &) const
  {
    return _grad_phi_neighbor;
  }
  const VariablePhiSecond & secondPhiNeighbor(const MooseVariableField<Real> &) const
  {
    return _second_phi_neighbor;
  }

  const VariablePhiValue & phiFaceNeighbor(const MooseVariableField<Real> &) const
  {
    return _phi_face_neighbor;
  }
  const VariablePhiGradient & gradPhiFaceNeighbor(const MooseVariableField<Real> &) const
  {
    return _grad_phi_face_neighbor;
  }
  const VariablePhiSecond & secondPhiFaceNeighbor(const MooseVariableField<Real> &) const
  {
    return _second_phi_face_neighbor;
  }

  const VectorVariablePhiValue & phi(const MooseVariableField<RealVectorValue> &) const
  {
    return _vector_phi;
  }
  const VectorVariablePhiGradient & gradPhi(const MooseVariableField<RealVectorValue> &) const
  {
    return _vector_grad_phi;
  }
  const VectorVariablePhiSecond & secondPhi(const MooseVariableField<RealVectorValue> &) const
  {
    return _vector_second_phi;
  }
  const VectorVariablePhiCurl & curlPhi(const MooseVariableField<RealVectorValue> &) const
  {
    return _vector_curl_phi;
  }
  const VectorVariablePhiDivergence & divPhi(const MooseVariableField<RealVectorValue> &) const
  {
    return _vector_div_phi;
  }

  const VectorVariablePhiValue & phiFace(const MooseVariableField<RealVectorValue> &) const
  {
    return _vector_phi_face;
  }
  const VectorVariablePhiGradient & gradPhiFace(const MooseVariableField<RealVectorValue> &) const
  {
    return _vector_grad_phi_face;
  }
  const VectorVariablePhiSecond & secondPhiFace(const MooseVariableField<RealVectorValue> &) const
  {
    return _vector_second_phi_face;
  }
  const VectorVariablePhiCurl & curlPhiFace(const MooseVariableField<RealVectorValue> &) const
  {
    return _vector_curl_phi_face;
  }
  const VectorVariablePhiDivergence & divPhiFace(const MooseVariableField<RealVectorValue> &) const
  {
    return _vector_div_phi_face;
  }

  const VectorVariablePhiValue & phiNeighbor(const MooseVariableField<RealVectorValue> &) const
  {
    return _vector_phi_neighbor;
  }
  const VectorVariablePhiGradient &
  gradPhiNeighbor(const MooseVariableField<RealVectorValue> &) const
  {
    return _vector_grad_phi_neighbor;
  }
  const VectorVariablePhiSecond &
  secondPhiNeighbor(const MooseVariableField<RealVectorValue> &) const
  {
    return _vector_second_phi_neighbor;
  }
  const VectorVariablePhiCurl & curlPhiNeighbor(const MooseVariableField<RealVectorValue> &) const
  {
    return _vector_curl_phi_neighbor;
  }
  const VectorVariablePhiDivergence &
  divPhiNeighbor(const MooseVariableField<RealVectorValue> &) const
  {
    return _vector_div_phi_neighbor;
  }

  const VectorVariablePhiValue & phiFaceNeighbor(const MooseVariableField<RealVectorValue> &) const
  {
    return _vector_phi_face_neighbor;
  }
  const VectorVariablePhiGradient &
  gradPhiFaceNeighbor(const MooseVariableField<RealVectorValue> &) const
  {
    return _vector_grad_phi_face_neighbor;
  }
  const VectorVariablePhiSecond &
  secondPhiFaceNeighbor(const MooseVariableField<RealVectorValue> &) const
  {
    return _vector_second_phi_face_neighbor;
  }
  const VectorVariablePhiCurl &
  curlPhiFaceNeighbor(const MooseVariableField<RealVectorValue> &) const
  {
    return _vector_curl_phi_face_neighbor;
  }
  const VectorVariablePhiDivergence &
  divPhiFaceNeighbor(const MooseVariableField<RealVectorValue> &) const
  {
    return _vector_div_phi_face_neighbor;
  }

  // Writeable references
  VariablePhiValue & phi(const MooseVariableField<Real> &) { return _phi; }
  VariablePhiGradient & gradPhi(const MooseVariableField<Real> &) { return _grad_phi; }
  VariablePhiSecond & secondPhi(const MooseVariableField<Real> &) { return _second_phi; }

  VariablePhiValue & phiFace(const MooseVariableField<Real> &) { return _phi_face; }
  VariablePhiGradient & gradPhiFace(const MooseVariableField<Real> &) { return _grad_phi_face; }
  VariablePhiSecond & secondPhiFace(const MooseVariableField<Real> &) { return _second_phi_face; }

  VariablePhiValue & phiNeighbor(const MooseVariableField<Real> &) { return _phi_neighbor; }
  VariablePhiGradient & gradPhiNeighbor(const MooseVariableField<Real> &)
  {
    return _grad_phi_neighbor;
  }
  VariablePhiSecond & secondPhiNeighbor(const MooseVariableField<Real> &)
  {
    return _second_phi_neighbor;
  }

  VariablePhiValue & phiFaceNeighbor(const MooseVariableField<Real> &)
  {
    return _phi_face_neighbor;
  }
  VariablePhiGradient & gradPhiFaceNeighbor(const MooseVariableField<Real> &)
  {
    return _grad_phi_face_neighbor;
  }
  VariablePhiSecond & secondPhiFaceNeighbor(const MooseVariableField<Real> &)
  {
    return _second_phi_face_neighbor;
  }

  // Writeable references with vector variable
  VectorVariablePhiValue & phi(const MooseVariableField<RealVectorValue> &) { return _vector_phi; }
  VectorVariablePhiGradient & gradPhi(const MooseVariableField<RealVectorValue> &)
  {
    return _vector_grad_phi;
  }
  VectorVariablePhiSecond & secondPhi(const MooseVariableField<RealVectorValue> &)
  {
    return _vector_second_phi;
  }
  VectorVariablePhiCurl & curlPhi(const MooseVariableField<RealVectorValue> &)
  {
    return _vector_curl_phi;
  }
  VectorVariablePhiDivergence & divPhi(const MooseVariableField<RealVectorValue> &)
  {
    return _vector_div_phi;
  }

  VectorVariablePhiValue & phiFace(const MooseVariableField<RealVectorValue> &)
  {
    return _vector_phi_face;
  }
  VectorVariablePhiGradient & gradPhiFace(const MooseVariableField<RealVectorValue> &)
  {
    return _vector_grad_phi_face;
  }
  VectorVariablePhiSecond & secondPhiFace(const MooseVariableField<RealVectorValue> &)
  {
    return _vector_second_phi_face;
  }
  VectorVariablePhiCurl & curlPhiFace(const MooseVariableField<RealVectorValue> &)
  {
    return _vector_curl_phi_face;
  }
  VectorVariablePhiDivergence & divPhiFace(const MooseVariableField<RealVectorValue> &)
  {
    return _vector_div_phi_face;
  }

  VectorVariablePhiValue & phiNeighbor(const MooseVariableField<RealVectorValue> &)
  {
    return _vector_phi_neighbor;
  }
  VectorVariablePhiGradient & gradPhiNeighbor(const MooseVariableField<RealVectorValue> &)
  {
    return _vector_grad_phi_neighbor;
  }
  VectorVariablePhiSecond & secondPhiNeighbor(const MooseVariableField<RealVectorValue> &)
  {
    return _vector_second_phi_neighbor;
  }
  VectorVariablePhiCurl & curlPhiNeighbor(const MooseVariableField<RealVectorValue> &)
  {
    return _vector_curl_phi_neighbor;
  }
  VectorVariablePhiDivergence & divPhiNeighbor(const MooseVariableField<RealVectorValue> &)
  {
    return _vector_div_phi_neighbor;
  }
  VectorVariablePhiValue & phiFaceNeighbor(const MooseVariableField<RealVectorValue> &)
  {
    return _vector_phi_face_neighbor;
  }
  VectorVariablePhiGradient & gradPhiFaceNeighbor(const MooseVariableField<RealVectorValue> &)
  {
    return _vector_grad_phi_face_neighbor;
  }
  VectorVariablePhiSecond & secondPhiFaceNeighbor(const MooseVariableField<RealVectorValue> &)
  {
    return _vector_second_phi_face_neighbor;
  }
  VectorVariablePhiCurl & curlPhiFaceNeighbor(const MooseVariableField<RealVectorValue> &)
  {
    return _vector_curl_phi_face_neighbor;
  }
  VectorVariablePhiDivergence & divPhiFaceNeighbor(const MooseVariableField<RealVectorValue> &)
  {
    return _vector_div_phi_face_neighbor;
  }

  // Writeable references with array variable
  VariablePhiValue & phi(const MooseVariableField<RealEigenVector> &) { return _phi; }
  VariablePhiGradient & gradPhi(const MooseVariableField<RealEigenVector> &) { return _grad_phi; }
  VariablePhiSecond & secondPhi(const MooseVariableField<RealEigenVector> &) { return _second_phi; }

  VariablePhiValue & phiFace(const MooseVariableField<RealEigenVector> &) { return _phi_face; }
  VariablePhiGradient & gradPhiFace(const MooseVariableField<RealEigenVector> &)
  {
    return _grad_phi_face;
  }
  VariablePhiSecond & secondPhiFace(const MooseVariableField<RealEigenVector> &)
  {
    return _second_phi_face;
  }

  VariablePhiValue & phiNeighbor(const MooseVariableField<RealEigenVector> &)
  {
    return _phi_neighbor;
  }
  VariablePhiGradient & gradPhiNeighbor(const MooseVariableField<RealEigenVector> &)
  {
    return _grad_phi_neighbor;
  }
  VariablePhiSecond & secondPhiNeighbor(const MooseVariableField<RealEigenVector> &)
  {
    return _second_phi_neighbor;
  }

  VariablePhiValue & phiFaceNeighbor(const MooseVariableField<RealEigenVector> &)
  {
    return _phi_face_neighbor;
  }
  VariablePhiGradient & gradPhiFaceNeighbor(const MooseVariableField<RealEigenVector> &)
  {
    return _grad_phi_face_neighbor;
  }
  VariablePhiSecond & secondPhiFaceNeighbor(const MooseVariableField<RealEigenVector> &)
  {
    return _second_phi_face_neighbor;
  }

  template <typename OutputType>
  const typename OutputTools<OutputType>::VariablePhiValue & fePhi(FEType type) const
  {
    buildFE(type);
    return _fe_shape_data[type]->_phi;
  }

  template <typename OutputType>
  const typename OutputTools<OutputType>::VariablePhiGradient & feGradPhi(FEType type) const
  {
    buildFE(type);
    return _fe_shape_data[type]->_grad_phi;
  }

  template <typename OutputType>
  const ADTemplateVariablePhiGradient<OutputType> & feADGradPhi(FEType type) const
  {
    return _ad_grad_phi_data[type];
  }

  template <typename OutputType>
  const typename OutputTools<OutputType>::VariablePhiSecond & feSecondPhi(FEType type) const
  {
    _need_second_derivative.insert(type);
    buildFE(type);
    return _fe_shape_data[type]->_second_phi;
  }

  template <typename OutputType>
  const typename OutputTools<OutputType>::VariablePhiValue & fePhiLower(FEType type) const;

  template <typename OutputType>
  const typename OutputTools<OutputType>::VariablePhiValue & feDualPhiLower(FEType type) const;

  template <typename OutputType>
  const typename OutputTools<OutputType>::VariablePhiGradient & feGradPhiLower(FEType type) const;

  template <typename OutputType>
  const typename OutputTools<OutputType>::VariablePhiGradient &
  feGradDualPhiLower(FEType type) const;

  template <typename OutputType>
  const typename OutputTools<OutputType>::VariablePhiValue & fePhiFace(FEType type) const
  {
    buildFaceFE(type);
    return _fe_shape_data_face[type]->_phi;
  }

  template <typename OutputType>
  const typename OutputTools<OutputType>::VariablePhiGradient & feGradPhiFace(FEType type) const
  {
    buildFaceFE(type);
    return _fe_shape_data_face[type]->_grad_phi;
  }

  template <typename OutputType>
  const ADTemplateVariablePhiGradient<OutputType> & feADGradPhiFace(FEType type) const
  {
    return _ad_grad_phi_data_face[type];
  }

  /**
   * Request that face reinitialization compute the AD shape function gradients. Variables call this
   * when an object needs their AD gradient or their AD face test function gradients.
   */
  void needADGradPhiFace() const { _need_ad_grad_phi_face = true; }

  /**
   * Request that element reinitialization compute the AD shape function gradients. Variables call
   * this when an object needs their AD gradient or their AD test function gradients.
   */
  void needADGradPhi() const { _need_ad_grad_phi = true; }

  template <typename OutputType>
  const typename OutputTools<OutputType>::VariablePhiSecond & feSecondPhiFace(FEType type) const
  {
    _need_second_derivative.insert(type);
    buildFaceFE(type);
    return _fe_shape_data_face[type]->_second_phi;
  }

  template <typename OutputType>
  const typename OutputTools<OutputType>::VariablePhiValue & fePhiNeighbor(FEType type) const
  {
    buildNeighborFE(type);
    return _fe_shape_data_neighbor[type]->_phi;
  }

  template <typename OutputType>
  const typename OutputTools<OutputType>::VariablePhiGradient & feGradPhiNeighbor(FEType type) const
  {
    buildNeighborFE(type);
    return _fe_shape_data_neighbor[type]->_grad_phi;
  }

  template <typename OutputType>
  const typename OutputTools<OutputType>::VariablePhiSecond & feSecondPhiNeighbor(FEType type) const
  {
    _need_second_derivative_neighbor.insert(type);
    buildNeighborFE(type);
    return _fe_shape_data_neighbor[type]->_second_phi;
  }

  template <typename OutputType>
  const typename OutputTools<OutputType>::VariablePhiValue & fePhiFaceNeighbor(FEType type) const
  {
    buildFaceNeighborFE(type);
    return _fe_shape_data_face_neighbor[type]->_phi;
  }

  template <typename OutputType>
  const typename OutputTools<OutputType>::VariablePhiGradient &
  feGradPhiFaceNeighbor(FEType type) const
  {
    buildFaceNeighborFE(type);
    return _fe_shape_data_face_neighbor[type]->_grad_phi;
  }

  template <typename OutputType>
  const typename OutputTools<OutputType>::VariablePhiSecond &
  feSecondPhiFaceNeighbor(FEType type) const
  {
    _need_second_derivative_neighbor.insert(type);
    buildFaceNeighborFE(type);
    return _fe_shape_data_face_neighbor[type]->_second_phi;
  }

  template <typename OutputType>
  const typename OutputTools<OutputType>::VariablePhiCurl & feCurlPhi(FEType type) const
  {
    _need_curl.insert(type);
    buildFE(type);
    return _fe_shape_data[type]->_curl_phi;
  }

  template <typename OutputType>
  const typename OutputTools<OutputType>::VariablePhiCurl & feCurlPhiFace(FEType type) const
  {
    _need_curl.insert(type);
    buildFaceFE(type);
    return _fe_shape_data_face[type]->_curl_phi;
  }

  template <typename OutputType>
  const typename OutputTools<OutputType>::VariablePhiCurl & feCurlPhiNeighbor(FEType type) const
  {
    _need_curl.insert(type);
    buildNeighborFE(type);
    return _fe_shape_data_neighbor[type]->_curl_phi;
  }

  template <typename OutputType>
  const typename OutputTools<OutputType>::VariablePhiCurl & feCurlPhiFaceNeighbor(FEType type) const
  {
    _need_curl.insert(type);
    buildFaceNeighborFE(type);
    return _fe_shape_data_face_neighbor[type]->_curl_phi;
  }

  template <typename OutputType>
  const typename OutputTools<OutputType>::VariablePhiDivergence & feDivPhi(FEType type) const
  {
    buildFE(type);
    return _fe_shape_data[type]->_div_phi;
  }

  template <typename OutputType>
  const typename OutputTools<OutputType>::VariablePhiDivergence & feDivPhiFace(FEType type) const
  {
    buildFaceFE(type);
    return _fe_shape_data_face[type]->_div_phi;
  }

  template <typename OutputType>
  const typename OutputTools<OutputType>::VariablePhiDivergence &
  feDivPhiNeighbor(FEType type) const
  {
    buildNeighborFE(type);
    return _fe_shape_data_neighbor[type]->_div_phi;
  }

  template <typename OutputType>
  const typename OutputTools<OutputType>::VariablePhiDivergence &
  feDivPhiFaceNeighbor(FEType type) const
  {
    buildFaceNeighborFE(type);
    return _fe_shape_data_face_neighbor[type]->_div_phi;
  }

  /// On-demand computation of volume element accounting for RZ/RSpherical
  Real elementVolume(const Elem * elem) const;

  /**
   * Set the pointer to the XFEM controller object
   */
  void setXFEM(std::shared_ptr<XFEMInterface> xfem) { _xfem = xfem; }

  /**
   * Assign the displacement numbers and directions
   */
  void assignDisplacements(
      std::vector<std::pair<unsigned int, unsigned short>> && disp_numbers_and_directions);

  /**
   * Helper function for assembling residual contriubutions on local
   * quadrature points for an array kernel, bc, etc.
   * @param re The local residual
   * @param i The local test function index
   * @param ntest The number of test functions
   * @param v The residual contribution on the current qp
   */
  void saveLocalArrayResidual(DenseVector<Number> & re,
                              unsigned int i,
                              unsigned int ntest,
                              const RealEigenVector & v) const
  {
    for (unsigned int j = 0; j < v.size(); ++j, i += ntest)
      re(i) += v(j);
  }

  void saveLocalADArray(std::vector<ADReal> & re,
                        unsigned int i,
                        unsigned int ntest,
                        const ADRealEigenVector & v) const;

  /**
   * Helper function for assembling diagonal Jacobian contriubutions on local
   * quadrature points for an array kernel, bc, etc.
   * @param ke The local Jacobian
   * @param i The local test function index
   * @param ntest The number of test functions
   * @param j The local shape function index
   * @param nphi The number of shape functions
   * @param v The diagonal Jacobian contribution on the current qp
   */
  void saveDiagLocalArrayJacobian(DenseMatrix<Number> & ke,
                                  unsigned int i,
                                  unsigned int ntest,
                                  unsigned int j,
                                  unsigned int nphi,
                                  unsigned int ivar,
                                  const RealEigenVector & v) const
  {
    unsigned int pace = (_component_block_diagonal[ivar] ? 0 : nphi);
    for (unsigned int k = 0; k < v.size(); ++k, i += ntest, j += pace)
      ke(i, j) += v(k);
  }

  /**
   * Helper function for assembling full Jacobian contriubutions on local
   * quadrature points for an array kernel, bc, etc.
   * @param ke The local Jacobian
   * @param i The local test function index
   * @param ntest The number of test functions
   * @param j The local shape function index
   * @param nphi The number of shape functions
   * @param ivar The array variable index
   * @param jvar The contributing variable index
   * @param v The full Jacobian contribution from a variable on the current qp
   */
  void saveFullLocalArrayJacobian(DenseMatrix<Number> & ke,
                                  unsigned int i,
                                  unsigned int ntest,
                                  unsigned int j,
                                  unsigned int nphi,
                                  unsigned int ivar,
                                  unsigned int jvar,
                                  const RealEigenMatrix & v) const
  {
    if (ivar == jvar && _component_block_diagonal[ivar])
    {
      for (unsigned int k = 0; k < v.rows(); ++k, i += ntest)
        ke(i, j) += v(k, k);
    }
    else
    {
      const unsigned int saved_j = j;
      for (unsigned int k = 0; k < v.rows(); ++k, i += ntest)
      {
        j = saved_j;
        for (unsigned int l = 0; l < v.cols(); ++l, j += nphi)
          ke(i, j) += v(k, l);
      }
    }
  }

  DenseVector<Real> getJacobianDiagonal(const DenseMatrix<Number> & ke)
  {
    unsigned int rows = ke.m();
    unsigned int cols = ke.n();
    DenseVector<Real> diag(rows);
    for (unsigned int i = 0; i < rows; i++)
      // % operation is needed to account for cases of no component coupling of array variables
      diag(i) = ke(i, i % cols);
    return diag;
  }

  /**
   * Attaches the current elem/volume quadrature rule to the given fe.  The
   * current subdomain (as set via setCurrentSubdomainID is used to determine
   * the correct rule.  The attached quadrature rule is also returned.
   */
  inline const libMesh::QBase * attachQRuleElem(unsigned int dim, FEBase & fe)
  {
    auto qrule = qrules(dim).vol.get();
    fe.attach_quadrature_rule(qrule);
    return qrule;
  }

  /**
   * Attaches the current face/area quadrature rule to the given fe.  The
   * current subdomain (as set via setCurrentSubdomainID is used to determine
   * the correct rule.  The attached quadrature rule is also returned.
   */
  inline const libMesh::QBase * attachQRuleFace(unsigned int dim, FEBase & fe)
  {
    auto qrule = qrules(dim).face.get();
    fe.attach_quadrature_rule(qrule);
    return qrule;
  }

  /**
   * Modify the weights when using the arbitrary quadrature rule. The intention is to use this when
   * you wish to supply your own quadrature after calling reinit at physical points.
   *
   * You should only use this if the arbitrary quadrature is the current quadrature rule!
   *
   * @param weights The weights to fill into _current_JxW
   */
  void modifyArbitraryWeights(const std::vector<Real> & weights);

  /**
   * @return whether we are computing a residual
   */
  bool computingResidual() const { return _computing_residual; }

  /**
   * @return whether we are computing a Jacobian
   */
  bool computingJacobian() const { return _computing_jacobian; }

  /**
   * @return whether we are computing a residual and a Jacobian simultaneously
   */
  bool computingResidualAndJacobian() const { return _computing_residual_and_jacobian; }

  /**
   * @return The current mortar segment element
   */
  const Elem * const & msmElem() const { return _msm_elem; }

  /**
   * Set the displacement derivatives of the current mortar segment geometry. Call this after
   * reinitMortarElem() and before the face and lower-dimensional reinits at the segment
   * quadrature points. Until clearMortarSegmentGeometryDerivatives() is called, those reinits
   * also compute the AD shape function values at the moving quadrature points, and this method
   * computes the AD quadrature points on both faces and the AD mortar segment JxW and coordinate
   * transformation. The values of all AD quantities equal their Real counterparts.
   * @param secondary_face The secondary lower-dimensional face element
   * @param secondary_xi The quadrature points in the reference coordinates of \p secondary_face,
   * with their displacement derivatives
   * @param primary_face The primary lower-dimensional face element
   * @param primary_xi The quadrature points in the reference coordinates of \p primary_face, with
   * their displacement derivatives
   * @param msm_nodes The positions of the mortar segment nodes with their displacement
   * derivatives
   */
  void setMortarSegmentGeometryDerivatives(const Elem & secondary_face,
                                           const std::vector<ADPoint> & secondary_xi,
                                           const Elem & primary_face,
                                           const std::vector<ADPoint> & primary_xi,
                                           const std::vector<ADPoint> & msm_nodes);

  /**
   * Stop computing the AD mortar segment geometry quantities
   */
  void clearMortarSegmentGeometryDerivatives() { _mortar_segment_geometry_derivatives = false; }

  /**
   * @return Whether the displacement derivatives of the current mortar segment geometry are set,
   * which is the case only while derivatives are computed
   */
  const bool & mortarSegmentGeometryDerivatives() const
  {
    return _mortar_segment_geometry_derivatives;
  }

  /**
   * @return The current position of the node with local index \p node_index on the face \p face,
   * with the derivatives with respect to the displacement degrees of freedom of this assembly's
   * system, see Moose::Mortar::nodalCoordinate()
   */
  ADPoint adNodalPoint(const Elem & face, unsigned int node_index) const;

  /**
   * Request the AD shape function values of \p type at the mortar segment quadrature points for
   * the data of \p element_type. Objects request them at construction; while mortar segment
   * geometry derivatives are set, the face and lower-dimensional reinits compute every requested
   * type.
   * @param element_type The secondary interior face (Element), primary interior face (Neighbor),
   * or secondary lower-dimensional face (Lower)
   * @param type The finite element type
   * @param use_dual Whether to request the dual shape functions of \p type (Lower only)
   */
  void needADMortarPhi(Moose::ElementType element_type, FEType type, bool use_dual = false) const;

  /**
   * @return The requested AD shape function values of \p type at the mortar segment quadrature
   * points on the secondary interior face, the primary interior face, and the secondary
   * lower-dimensional face, respectively. They are filled while mortar segment geometry
   * derivatives are set.
   */
  const MooseArray<std::vector<ADReal>> & adMortarPhiFace(FEType type) const
  {
    return libmesh_map_find(_ad_mortar_phi_face, type);
  }
  const MooseArray<std::vector<ADReal>> & adMortarPhiFaceNeighbor(FEType type) const
  {
    return libmesh_map_find(_ad_mortar_phi_face_neighbor, type);
  }
  const MooseArray<std::vector<ADReal>> & adMortarPhiLower(FEType type, bool use_dual = false) const
  {
    return use_dual ? libmesh_map_find(_ad_mortar_phi_dual_lower, type)
                    : libmesh_map_find(_ad_mortar_phi_lower, type);
  }

  /**
   * @return The AD shape function values of \p type for the data of \p element_type at the
   * current mortar segment quadrature points, or nullptr if mortar segment geometry derivatives
   * are not set or \p type was not requested with needADMortarPhi()
   */
  const MooseArray<std::vector<ADReal>> *
  adMortarPhi(Moose::ElementType element_type, FEType type, bool use_dual = false) const;

  /**
   * @return The AD quadrature points of the current mortar segment on the secondary and primary
   * faces
   */
  const MooseArray<ADPoint> & adQPointsMortarSecondary() const
  {
    return _ad_q_points_mortar_secondary;
  }
  const MooseArray<ADPoint> & adQPointsMortarPrimary() const { return _ad_q_points_mortar_primary; }

  /**
   * @return The AD JxW and coordinate transformation of the current mortar segment
   */
  const MooseArray<ADReal> & adJxWMortar() const { return _ad_JxW_msm; }
  const MooseArray<ADReal> & adMortarCoordTransformation() const { return _ad_coord_msm; }

  /**
   * Prepare helper FEs for p-refinement. The helper FEs are used for physical locations of
   * quadrature points and JxW, and should not apply element p-levels to their own basis.
   */
  void preparePRefinement();

  /**
   * Set the current lower dimensional element. This may be null
   */
  void setCurrentLowerDElem(const Elem * const lower_d_elem);

private:
  /**
   * The reference-to-physical map of an element at quadrature points with possible dependence on
   * the nonlinear displacement variables. computeSinglePointMapAD fills every member that the
   * element dimension uses; the physical points only when requested.
   */
  struct ADElemMap
  {
    /// Physical derivatives with respect to the reference coordinates
    std::vector<VectorValue<ADReal>> dxyzdxi;
    std::vector<VectorValue<ADReal>> dxyzdeta;
    std::vector<VectorValue<ADReal>> dxyzdzeta;
    /// Jacobian determinant
    std::vector<ADReal> jac;
    /// Jacobian determinant times the quadrature weight
    MooseArray<ADReal> JxW;
    /// Physical quadrature points
    MooseArray<VectorValue<ADReal>> q_points;
    /// Inverse map: reference derivatives with respect to the physical coordinates
    std::vector<ADReal> dxidx;
    std::vector<ADReal> dxidy;
    std::vector<ADReal> dxidz;
    std::vector<ADReal> detadx;
    std::vector<ADReal> detady;
    std::vector<ADReal> detadz;
    std::vector<ADReal> dzetadx;
    std::vector<ADReal> dzetady;
    std::vector<ADReal> dzetadz;
  };

  /**
   * Just an internal helper function to reinit the volume FE objects.
   *
   * @param elem The element we are using to reinit
   */
  void reinitFE(const Elem * elem);

  /**
   * Just an internal helper function to reinit the face FE objects.
   *
   * @param elem The element we are using to reinit
   * @param side The side of the element we are reiniting on
   */
  void reinitFEFace(const Elem * elem, unsigned int side);

  void computeFaceMap(const Elem & elem, const unsigned int side, const std::vector<Real> & qw);

  void reinitFEFaceNeighbor(const Elem * neighbor, const std::vector<Point> & reference_points);

  void reinitFENeighbor(const Elem * neighbor, const std::vector<Point> & reference_points);

  template <typename Points, typename Coords>
  void setCoordinateTransformation(const libMesh::QBase * qrule,
                                   const Points & q_points,
                                   Coords & coord,
                                   SubdomainID sub_id);

  void computeCurrentElemVolume();

  void computeCurrentFaceVolume();

  void computeCurrentNeighborVolume();

  /**
   * Update the integration weights for XFEM partial elements.
   * This only affects the weights if XFEM is used and if the element is cut.
   * @param elem The element for which the weights are adjusted
   */
  void modifyWeightsDueToXFEM(const Elem * elem);

  /**
   * Update the face integration weights for XFEM partial elements.
   * This only affects the weights if XFEM is used and if the element is cut.
   * @param elem The element for which the weights are adjusted
   * @param side The side of element for which the weights are adjusted
   */
  void modifyFaceWeightsDueToXFEM(const Elem * elem, unsigned int side = 0);

  /**
   * compute gradient of phi possibly with derivative information with respect to nonlinear
   * displacement variables
   */
  template <typename OutputType>
  void computeGradPhiAD(const Elem * elem,
                        unsigned int n_qp,
                        ADTemplateVariablePhiGradient<OutputType> & grad_phi,
                        libMesh::FEGenericBase<OutputType> * fe,
                        const ADElemMap & map);

  /**
   * resize any objects that contribute to automatic differentiation-related mapping calculations
   */
  void
  resizeADMappingObjects(unsigned int n_qp, unsigned int dim, bool compute_points, ADElemMap & map);

  /**
   * compute the finite element reference-physical mapping quantities (such as JxW) with possible
   * dependence on nonlinear displacement variables at a single quadrature point
   * @param elem The element, which supplies the dimension and the error output
   * @param node_points The positions of the mapping nodes
   * @param fe_map The map of \p elem, reinitialized at the quadrature points
   * @param qw The quadrature weights
   * @param p The quadrature point index
   * @param compute_points Whether to compute the physical quadrature point
   * @param map The AD map to fill at \p p, previously resized by resizeADMappingObjects
   */
  void computeSinglePointMapAD(const Elem & elem,
                               const std::vector<VectorValue<ADReal>> & node_points,
                               const libMesh::FEMap & fe_map,
                               const std::vector<Real> & qw,
                               unsigned p,
                               bool compute_points,
                               ADElemMap & map);

  /**
   * Fill _ad_elem_node_points with the positions of the nodes of \p elem, with derivatives with
   * respect to the displacement degrees of freedom when \p do_derivatives is true. A node without
   * degrees of freedom of a displacement variable, such as a TET14 face node with SECOND order
   * displacements, is displaced by interpolating the displacement from the other element nodes, so
   * its position depends on their degrees of freedom.
   */
  void computeADElemNodePoints(const Elem & elem, bool do_derivatives);

  /**
   * Add local residuals of all field variables for a tag onto the tag's residual vector
   */
  void addResidual(const VectorTag & vector_tag);
  /**
   * Add local neighbor residuals of all field variables for a tag onto the tag's residual vector
   */
  void addResidualNeighbor(const VectorTag & vector_tag);
  /**
   * Add local lower-dimensional block residuals of all field variables for a tag onto the tag's
   * residual vector
   */
  void addResidualLower(const VectorTag & vector_tag);
  /**
   * Add residuals of all scalar variables for a tag onto the tag's residual vector
   */
  void addResidualScalar(const VectorTag & vector_tag);

  /**
   * Clears all of the cached residuals for a specific vector tag
   */
  void clearCachedResiduals(const VectorTag & vector_tag);

  /**
   * Cache individual residual contributions.  These will ultimately get added to the residual when
   * addCachedResidual() is called.
   *
   * @param dof The degree of freedom to add the residual contribution to
   * @param value The value of the residual contribution.
   * @param TagID  the contribution should go to this tagged residual
   */
  void cacheResidual(dof_id_type dof, Real value, TagID tag_id);

  /**
   * Cache individual residual contributions.  These will ultimately get added to the residual when
   * addCachedResidual() is called.
   *
   * @param dof The degree of freedom to add the residual contribution to
   * @param value The value of the residual contribution.
   * @param tags the contribution should go to all these tags
   */
  void cacheResidual(dof_id_type dof, Real value, const std::set<TagID> & tags);

  /**
   * Appling scaling, constraints to the local residual block and populate the full DoF indices
   * for array variable.
   */
  void processLocalResidual(DenseVector<Number> & res_block,
                            std::vector<dof_id_type> & dof_indices,
                            const std::vector<Real> & scaling_factor);

  /**
   * Add a local residual block to a global residual vector with proper scaling.
   */
  void addResidualBlock(NumericVector<Number> & residual,
                        DenseVector<Number> & res_block,
                        const std::vector<dof_id_type> & dof_indices,
                        const std::vector<Real> & scaling_factor);

  /**
   * Push a local residual block with proper scaling into cache.
   */
  void cacheResidualBlock(std::vector<Real> & cached_residual_values,
                          std::vector<dof_id_type> & cached_residual_rows,
                          DenseVector<Number> & res_block,
                          const std::vector<dof_id_type> & dof_indices,
                          const std::vector<Real> & scaling_factor);

  /**
   * Set a local residual block to a global residual vector with proper scaling.
   */
  void setResidualBlock(NumericVector<Number> & residual,
                        DenseVector<Number> & res_block,
                        const std::vector<dof_id_type> & dof_indices,
                        const std::vector<Real> & scaling_factor);

  /**
   * Add a local Jacobian block to a global Jacobian with proper scaling.
   */
  void addJacobianBlock(libMesh::SparseMatrix<Number> & jacobian,
                        DenseMatrix<Number> & jac_block,
                        const MooseVariableBase & ivar,
                        const MooseVariableBase & jvar,
                        const std::vector<dof_id_type> & idof_indices,
                        const std::vector<dof_id_type> & jdof_indices);

  /**
   * Push a local Jacobian block with proper scaling into cache for a certain tag.
   */
  void cacheJacobianBlock(const DenseMatrix<Number> & jac_block,
                          const MooseVariableBase & ivar,
                          const MooseVariableBase & jvar,
                          const std::vector<dof_id_type> & idof_indices,
                          const std::vector<dof_id_type> & jdof_indices,
                          TagID tag);

  /**
   * Push non-zeros of a local Jacobian block with proper scaling into cache for a certain tag.
   */
  void cacheJacobianBlockNonzero(const DenseMatrix<Number> & jac_block,
                                 const MooseVariableBase & ivar,
                                 const MooseVariableBase & jvar,
                                 const std::vector<dof_id_type> & idof_indices,
                                 const std::vector<dof_id_type> & jdof_indices,
                                 TagID tag);

  /**
   * Adds element matrices for ivar rows and jvar columns to the global Jacobian matrices.
   */
  void addJacobianCoupledVarPair(const MooseVariableBase & ivar, const MooseVariableBase & jvar);

  /**
   * Caches element matrix for ivar rows and jvar columns
   */
  void cacheJacobianCoupledVarPair(const MooseVariableBase & ivar, const MooseVariableBase & jvar);

  /**
   * Clear any currently cached jacobians
   *
   * This is automatically called by setCachedJacobian
   */
  void clearCachedJacobian();

  /**
   * Build FEs with a type
   * @param type The type of FE
   */
  void buildFE(FEType type) const;

  /**
   * Build FEs for a face with a type
   * @param type The type of FE
   */
  void buildFaceFE(FEType type) const;

  /**
   * Build FEs for a neighbor with a type
   * @param type The type of FE
   */
  void buildNeighborFE(FEType type) const;

  /**
   * Build FEs for a neighbor face with a type
   * @param type The type of FE
   */
  void buildFaceNeighborFE(FEType type) const;

  /**
   * Build FEs for a lower dimensional element with a type
   * @param type The type of FE
   */
  void buildLowerDFE(FEType type) const;

  void buildLowerDDualFE(FEType type) const;

  /**
   * Build Vector FEs with a type
   * @param type The type of FE
   */
  void buildVectorFE(FEType type) const;

  /**
   * Build Vector FEs for a face with a type
   * @param type The type of FE
   */
  void buildVectorFaceFE(FEType type) const;

  /**
   * Build Vector FEs for a neighbor with a type
   * @param type The type of FE
   */
  void buildVectorNeighborFE(FEType type) const;

  /**
   * Build Vector FEs for a neighbor face with a type
   * @param type The type of FE
   */
  void buildVectorFaceNeighborFE(FEType type) const;

  /**
   * Build Vector FEs for a lower dimensional element with a type
   * @param type The type of FE
   */
  void buildVectorLowerDFE(FEType type) const;
  void buildVectorDualLowerDFE(FEType type) const;

  /**
   * Sets whether or not Jacobian coupling between \p ivar and \p jvar is used
   * to the value \p used
   */
  void jacobianBlockUsed(TagID tag, unsigned int ivar, unsigned int jvar, bool used)
  {
    _jacobian_block_used[tag][ivar][_block_diagonal_matrix ? 0 : jvar] = used;
  }

  /**
   * Return a flag to indicate if a particular coupling Jacobian block
   * between \p ivar and \p jvar is used
   */
  char jacobianBlockUsed(TagID tag, unsigned int ivar, unsigned int jvar) const
  {
    return _jacobian_block_used[tag][ivar][_block_diagonal_matrix ? 0 : jvar];
  }

  /**
   * Sets whether or not neighbor Jacobian coupling between \p ivar and \p jvar is used
   * to the value \p used
   */
  void jacobianBlockNeighborUsed(TagID tag, unsigned int ivar, unsigned int jvar, bool used)
  {
    _jacobian_block_neighbor_used[tag][ivar][_block_diagonal_matrix ? 0 : jvar] = used;
  }

  /**
   * Return a flag to indicate if a particular coupling neighbor Jacobian block
   * between \p ivar and \p jvar is used
   */
  char jacobianBlockNeighborUsed(TagID tag, unsigned int ivar, unsigned int jvar) const
  {
    return _jacobian_block_neighbor_used[tag][ivar][_block_diagonal_matrix ? 0 : jvar];
  }

  /**
   * Sets whether or not lower Jacobian coupling between \p ivar and \p jvar is used
   * to the value \p used
   */
  void jacobianBlockLowerUsed(TagID tag, unsigned int ivar, unsigned int jvar, bool used)
  {
    _jacobian_block_lower_used[tag][ivar][_block_diagonal_matrix ? 0 : jvar] = used;
  }

  /**
   * Return a flag to indicate if a particular coupling lower Jacobian block
   * between \p ivar and \p jvar is used
   */
  char jacobianBlockLowerUsed(TagID tag, unsigned int ivar, unsigned int jvar) const
  {
    return _jacobian_block_lower_used[tag][ivar][_block_diagonal_matrix ? 0 : jvar];
  }

  /**
   * Sets whether or not nonlocal Jacobian coupling between \p ivar and \p jvar is used
   * to the value \p used
   */
  void jacobianBlockNonlocalUsed(TagID tag, unsigned int ivar, unsigned int jvar, bool used)
  {
    _jacobian_block_nonlocal_used[tag][ivar][_block_diagonal_matrix ? 0 : jvar] = used;
  }

  /**
   * Return a flag to indicate if a particular coupling nonlocal Jacobian block
   * between \p ivar and \p jvar is used
   */
  char jacobianBlockNonlocalUsed(TagID tag, unsigned int ivar, unsigned int jvar) const
  {
    return _jacobian_block_nonlocal_used[tag][ivar][_block_diagonal_matrix ? 0 : jvar];
  }

  /**
   * request phi, dphi, xyz, JxW, etc. data through the FE helper functions
   */
  void helpersRequestData();

  SystemBase & _sys;
  SubProblem & _subproblem;

  const bool _displaced;

  /// Coupling matrices
  const libMesh::CouplingMatrix * _cm;
  const libMesh::CouplingMatrix & _nonlocal_cm;

  /// Whether we are currently computing the residual
  const bool & _computing_residual;

  /// Whether we are currently computing the Jacobian
  const bool & _computing_jacobian;

  /// Whether we are currently computing the residual and Jacobian
  const bool & _computing_residual_and_jacobian;

  /// Entries in the coupling matrix for field variables
  std::vector<std::pair<MooseVariableFieldBase *, MooseVariableFieldBase *>> _cm_ff_entry;
  /// Entries in the coupling matrix for field variables vs scalar variables
  std::vector<std::pair<MooseVariableFieldBase *, MooseVariableScalar *>> _cm_fs_entry;
  /// Entries in the coupling matrix for scalar variables vs field variables
  std::vector<std::pair<MooseVariableScalar *, MooseVariableFieldBase *>> _cm_sf_entry;
  /// Entries in the coupling matrix for scalar variables
  std::vector<std::pair<MooseVariableScalar *, MooseVariableScalar *>> _cm_ss_entry;
  /// Entries in the coupling matrix for field variables for nonlocal calculations
  std::vector<std::pair<MooseVariableFieldBase *, MooseVariableFieldBase *>> _cm_nonlocal_entry;
  /// Flag that indicates if the jacobian block was used
  std::vector<std::vector<std::vector<unsigned char>>> _jacobian_block_used;
  std::vector<std::vector<std::vector<unsigned char>>> _jacobian_block_nonlocal_used;
  /// Flag that indicates if the jacobian block for neighbor was used
  std::vector<std::vector<std::vector<unsigned char>>> _jacobian_block_neighbor_used;
  /// Flag that indicates if the jacobian block for the lower dimensional element was used
  std::vector<std::vector<std::vector<unsigned char>>> _jacobian_block_lower_used;
  /// DOF map
  const libMesh::DofMap & _dof_map;
  /// Thread number (id)
  THREAD_ID _tid;

  MooseMesh & _mesh;

  unsigned int _mesh_dimension;

  /// The finite element type of the FE helper classes. The helper class gives us data like JxW, the
  /// physical quadrature point locations, etc.
  const FEType _helper_type;

  /// Whether user code requested a \p FEType the same as our \p _helper_type
  mutable bool _user_added_fe_of_helper_type;
  mutable bool _user_added_fe_face_of_helper_type;
  mutable bool _user_added_fe_face_neighbor_of_helper_type;
  mutable bool _user_added_fe_neighbor_of_helper_type;
  mutable bool _user_added_fe_lower_of_helper_type;

  /// Containers for holding unique FE helper types if we are doing p-refinement. If we are not
  /// doing p-refinement then the helper data is owned by the \p _fe data members
  std::vector<std::unique_ptr<FEBase>> _unique_fe_helper;
  std::vector<std::unique_ptr<FEBase>> _unique_fe_face_helper;
  std::vector<std::unique_ptr<FEBase>> _unique_fe_face_neighbor_helper;
  std::vector<std::unique_ptr<FEBase>> _unique_fe_neighbor_helper;
  std::vector<std::unique_ptr<FEBase>> _unique_fe_lower_helper;

  /// Whether we are currently building the FE classes for the helpers
  bool _building_helpers;

  /// The XFEM controller
  std::shared_ptr<XFEMInterface> _xfem;

  /// The "volume" fe object that matches the current elem
  std::map<FEType, FEBase *> _current_fe;
  /// The "face" fe object that matches the current elem
  std::map<FEType, FEBase *> _current_fe_face;
  /// The "neighbor" fe object that matches the current elem
  std::map<FEType, FEBase *> _current_fe_neighbor;
  /// The "neighbor face" fe object that matches the current elem
  std::map<FEType, FEBase *> _current_fe_face_neighbor;

  /// The "volume" vector fe object that matches the current elem
  std::map<FEType, FEVectorBase *> _current_vector_fe;
  /// The "face" vector fe object that matches the current elem
  std::map<FEType, FEVectorBase *> _current_vector_fe_face;
  /// The "neighbor" vector fe object that matches the current elem
  std::map<FEType, FEVectorBase *> _current_vector_fe_neighbor;
  /// The "neighbor face" vector fe object that matches the current elem
  std::map<FEType, FEVectorBase *> _current_vector_fe_face_neighbor;

  /**** Volume Stuff ****/

  /// Each dimension's actual fe objects indexed on type
  mutable std::map<unsigned int, std::map<FEType, FEBase *>> _fe;
  /// Each dimension's actual vector fe objects indexed on type
  mutable std::map<unsigned int, std::map<FEType, FEVectorBase *>> _vector_fe;
  /// Each dimension's helper objects
  std::map<unsigned int, FEBase *> _holder_fe_helper;
  /// The current helper object for transforming coordinates
  FEBase * _current_fe_helper;
  /// The current current quadrature rule being used (could be either volumetric or arbitrary - for dirac kernels)
  libMesh::QBase * _current_qrule;
  /// The current volumetric quadrature for the element
  libMesh::QBase * _current_qrule_volume;
  /// The current arbitrary quadrature rule used within the element interior
  ArbitraryQuadrature * _current_qrule_arbitrary;
  /// The current arbitrary quadrature rule used on the element face
  ArbitraryQuadrature * _current_qrule_arbitrary_face;
  /// The current list of quadrature points
  MooseArray<Point> _current_q_points;
  /// The current list of transformed jacobian weights
  MooseArray<Real> _current_JxW;
  /// The coordinate system
  Moose::CoordinateSystemType _coord_type;
  /// The current coordinate transformation coefficients
  MooseArray<Real> _coord;
  /// The AD version of the current coordinate transformation coefficients
  MooseArray<ADReal> _ad_coord;

  /// Data structure for tracking/grouping a set of quadrature rules for a
  /// particular dimensionality of mesh element.
  struct QRules
  {
    QRules()
      : vol(nullptr),
        face(nullptr),
        arbitrary_vol(nullptr),
        arbitrary_face(nullptr),
        neighbor(nullptr)
    {
    }

    /// volume/elem (meshdim) quadrature rule
    std::unique_ptr<libMesh::QBase> vol;
    /// area/face (meshdim-1) quadrature rule
    std::unique_ptr<libMesh::QBase> face;
    /// finite volume face/flux quadrature rule (meshdim-1)
    std::unique_ptr<libMesh::QBase> fv_face;
    /// volume/elem (meshdim) custom points quadrature rule
    std::unique_ptr<ArbitraryQuadrature> arbitrary_vol;
    /// area/face (meshdim-1) custom points quadrature rule
    std::unique_ptr<ArbitraryQuadrature> arbitrary_face;
    /// area/face (meshdim-1) custom points quadrature rule for DG
    std::unique_ptr<ArbitraryQuadrature> neighbor;
  };

  /// Holds quadrature rules for each dimension.  These are created up front
  /// at the start of the simulation and reused/referenced for the remainder of
  /// the sim.  This data structure should generally be read/accessed via the
  /// qrules() function.
  std::unordered_map<SubdomainID, std::vector<QRules>> _qrules;

  /// This is an abstraction over the internal qrules function.  This is
  /// necessary for faces because (nodes of) faces can exists in more than one
  /// subdomain.  When this is the case, we need to use the quadrature rule from
  /// the subdomain that has the highest specified quadrature order.  So when
  /// you need to access a face quadrature rule, you should retrieve it via this
  /// function.
  libMesh::QBase * qruleFace(const Elem * elem, unsigned int side);
  ArbitraryQuadrature * qruleArbitraryFace(const Elem * elem, unsigned int side);

  template <typename T>
  T * qruleFaceHelper(const Elem * elem, unsigned int side, std::function<T *(QRules &)> rule_fn)
  {
    auto dim = elem->dim();
    auto neighbor = elem->neighbor_ptr(side);
    auto q = rule_fn(qrules(dim, elem->subdomain_id()));
    if (!neighbor)
      return q;

    // find the maximum face quadrature order for all blocks the face is in
    auto neighbor_block = neighbor->subdomain_id();
    if (neighbor_block == elem->subdomain_id())
      return q;

    auto q_neighbor = rule_fn(qrules(dim, neighbor_block));
    if (q->get_order() > q_neighbor->get_order())
      return q;
    return q_neighbor;
  }

  inline QRules & qrules(unsigned int dim) { return qrules(dim, _current_subdomain_id); }

  /// This is a helper function for accessing quadrature rules for a
  /// particular dimensionality of element.  All access to quadrature rules in
  /// Assembly should be done via this accessor function.
  inline QRules & qrules(unsigned int dim, SubdomainID block)
  {
    if (_qrules.find(block) == _qrules.end())
    {
      mooseAssert(_qrules.find(Moose::ANY_BLOCK_ID) != _qrules.end(),
                  "missing quadrature rules for specified block");
      mooseAssert(_qrules[Moose::ANY_BLOCK_ID].size() > dim,
                  "quadrature rules not sized property for dimension");
      return _qrules[Moose::ANY_BLOCK_ID][dim];
    }
    mooseAssert(_qrules.find(block) != _qrules.end(),
                "missing quadrature rules for specified block");
    mooseAssert(_qrules[block].size() > dim, "quadrature rules not sized property for dimension");
    return _qrules[block][dim];
  }

  /**** Face Stuff ****/

  /// types of finite elements
  mutable std::map<unsigned int, std::map<FEType, FEBase *>> _fe_face;
  /// types of vector finite elements
  mutable std::map<unsigned int, std::map<FEType, FEVectorBase *>> _vector_fe_face;
  /// Each dimension's helper objects
  std::map<unsigned int, FEBase *> _holder_fe_face_helper;
  /// helper object for transforming coordinates
  FEBase * _current_fe_face_helper;
  /// quadrature rule used on faces
  libMesh::QBase * _current_qrule_face;
  /// The current arbitrary quadrature rule used on element faces
  ArbitraryQuadrature * _current_qface_arbitrary;
  /// The current quadrature points on a face
  MooseArray<Point> _current_q_points_face;
  /// The current transformed jacobian weights on a face
  MooseArray<Real> _current_JxW_face;
  /// The current Normal vectors at the quadrature points.
  MooseArray<Point> _current_normals;
  /// Mapped normals
  std::vector<Eigen::Map<RealDIMValue>> _mapped_normals;
  /// The current tangent vectors at the quadrature points
  MooseArray<std::vector<Point>> _current_tangents;

  /// Extra element IDs
  std::vector<dof_id_type> _extra_elem_ids;
  /// Extra element IDs of neighbor
  std::vector<dof_id_type> _neighbor_extra_elem_ids;
  /// Holds pointers to the dimension's normal vectors
  std::map<unsigned int, const std::vector<Point> *> _holder_normals;

  /**** Neighbor Stuff ****/

  /// types of finite elements
  mutable std::map<unsigned int, std::map<FEType, FEBase *>> _fe_neighbor;
  mutable std::map<unsigned int, std::map<FEType, FEBase *>> _fe_face_neighbor;
  mutable std::map<unsigned int, std::map<FEType, FEVectorBase *>> _vector_fe_neighbor;
  mutable std::map<unsigned int, std::map<FEType, FEVectorBase *>> _vector_fe_face_neighbor;

  /// Each dimension's helper objects
  std::map<unsigned int, FEBase *> _holder_fe_neighbor_helper;
  std::map<unsigned int, FEBase *> _holder_fe_face_neighbor_helper;

  /// FE objects for lower dimensional elements
  mutable std::map<unsigned int, std::map<FEType, FEBase *>> _fe_lower;
  /// Vector FE objects for lower dimensional elements
  mutable std::map<unsigned int, std::map<FEType, FEVectorBase *>> _vector_fe_lower;
  /// helper object for transforming coordinates for lower dimensional element quadrature points
  std::map<unsigned int, FEBase *> _holder_fe_lower_helper;

  /// quadrature rule used on neighbors
  libMesh::QBase * _current_qrule_neighbor;
  /// The current quadrature points on the neighbor face
  MooseArray<Point> _current_q_points_face_neighbor;
  /// Flag to indicate that JxW_neighbor is needed
  mutable bool _need_JxW_neighbor;
  /// The current transformed jacobian weights on a neighbor's face
  MooseArray<Real> _current_JxW_neighbor;
  /// The current coordinate transformation coefficients
  MooseArray<Real> _coord_neighbor;
  /// The coordinate transformation coefficients evaluated on the quadrature points of the mortar
  /// segment mesh
  MooseArray<Real> _coord_msm;

  /********** mortar stuff *************/

  /// A JxW for working on mortar segement elements
  const std::vector<Real> * _JxW_msm;
  /// A FE object for working on mortar segement elements
  std::unique_ptr<FEBase> _fe_msm;
  /// A qrule object for working on mortar segement elements. This needs to be a
  /// raw pointer because we need to be able to return a reference to it because
  /// we will be constructing other objects that need the qrule before the qrule
  /// is actually created
  libMesh::QBase * _qrule_msm;
  /// Flag specifying whether a custom quadrature rule has been specified for mortar segment mesh
  bool _custom_mortar_qrule;

  /// quadrature rule used on lower dimensional elements. This should always be
  /// the same as the face qrule
  libMesh::QBase * _current_qrule_lower;

protected:
  /// The current "element" we are currently on.
  const Elem * _current_elem;
  /// The current subdomain ID
  SubdomainID _current_subdomain_id;
  /// The current boundary ID
  BoundaryID _current_boundary_id;
  /// Volume of the current element
  Real _current_elem_volume;
  /// The current side of the selected element (valid only when working with sides)
  unsigned int _current_side;
  /// The current "element" making up the side we are currently on.
  const Elem * _current_side_elem;
  /// Volume of the current side element
  Real _current_side_volume;
  /// The current neighbor "element"
  const Elem * _current_neighbor_elem;
  /// The current neighbor subdomain ID
  SubdomainID _current_neighbor_subdomain_id;
  /// The current side of the selected neighboring element (valid only when working with sides)
  unsigned int _current_neighbor_side;
  /// The current side element of the ncurrent neighbor element
  const Elem * _current_neighbor_side_elem;
  /// true is apps need to compute neighbor element volume
  mutable bool _need_neighbor_elem_volume;
  /// Volume of the current neighbor
  Real _current_neighbor_volume;
  /// The current node we are working with
  const Node * _current_node;
  /// The current neighboring node we are working with
  const Node * _current_neighbor_node;
  /// Boolean to indicate whether current element volumes has been computed
  bool _current_elem_volume_computed;
  /// Boolean to indicate whether current element side volumes has been computed
  bool _current_side_volume_computed;

  /// The current lower dimensional element
  const Elem * _current_lower_d_elem;
  /// The current neighboring lower dimensional element
  const Elem * _current_neighbor_lower_d_elem;
  /// Whether we need to compute the lower dimensional element volume
  mutable bool _need_lower_d_elem_volume;
  /// The current lower dimensional element volume
  Real _current_lower_d_elem_volume;
  /// Whether we need to compute the neighboring lower dimensional element volume
  mutable bool _need_neighbor_lower_d_elem_volume;
  /// The current neighboring lower dimensional element volume
  Real _current_neighbor_lower_d_elem_volume;
  /// Whether dual shape functions need to be computed for mortar constraints
  bool _need_dual;

  /// This will be filled up with the physical points passed into reinitAtPhysical() if it is called.  Invalid at all other times.
  MooseArray<Point> _current_physical_points;

  /*
   * Residual contributions <tag_index, ivar>
   *
   * tag_index is the index into _residual_vector_tags, that is, _sub_Re[0] corresponds to the tag
   * with TagID _residual_vector_tags[0]._id
   *
   * When ivar corresponds to an array variable, the dense vector is in size of ndof * count,
   * where count is the number of components of the array variable. The local residual is ordered
   * as (r_i,j, i = 1,...,ndof; j = 1,...,count).
   *
   * Dense vectors for variables (ivar+i, i = 1,...,count) are empty.
   */
  std::vector<std::vector<DenseVector<Number>>> _sub_Re;
  std::vector<std::vector<DenseVector<Number>>> _sub_Rn;
  /// residual contributions for each variable from the lower dimensional element
  std::vector<std::vector<DenseVector<Number>>> _sub_Rl;

  /// auxiliary vector for scaling residuals (optimization to avoid expensive construction/destruction)
  DenseVector<Number> _tmp_Re;

  /*
   * Jacobian contributions <Tag, ivar, jvar>
   * When ivar corresponds to an array variable, the number of rows of the dense matrix is in size
   * of indof * icount, where icount is the number of components of ivar. When jvar corresponds to
   * an array variable, the number of columns of the dense matrix is in size of jndof * jcount,
   * where jcount is the number of components of jvar. The local residual is ordered as
   * (K_(i,j,k,l), k=1,...,jndof; l = 1,...,jcout; i = 1,...,indof; j = 1,...,icount).
   *
   * Dense matrices for variables (ivar+i, i = 1,...,icount) or (jvar+j, j = 1,...,jcount) are
   * empty.
   */
  std::vector<std::vector<std::vector<DenseMatrix<Number>>>> _sub_Kee;
  std::vector<std::vector<std::vector<DenseMatrix<Number>>>> _sub_Keg;

  /// jacobian contributions from the element and neighbor <Tag, ivar, jvar>
  std::vector<std::vector<std::vector<DenseMatrix<Number>>>> _sub_Ken;
  /// jacobian contributions from the neighbor and element <Tag, ivar, jvar>
  std::vector<std::vector<std::vector<DenseMatrix<Number>>>> _sub_Kne;
  /// jacobian contributions from the neighbor <Tag, ivar, jvar>
  std::vector<std::vector<std::vector<DenseMatrix<Number>>>> _sub_Knn;
  /// dlower/dlower
  std::vector<std::vector<std::vector<DenseMatrix<Number>>>> _sub_Kll;
  /// dlower/dsecondary (or dlower/delement)
  std::vector<std::vector<std::vector<DenseMatrix<Number>>>> _sub_Kle;
  /// dlower/dprimary (or dlower/dneighbor)
  std::vector<std::vector<std::vector<DenseMatrix<Number>>>> _sub_Kln;
  /// dsecondary/dlower (or delement/dlower)
  std::vector<std::vector<std::vector<DenseMatrix<Number>>>> _sub_Kel;
  /// dprimary/dlower (or dneighbor/dlower)
  std::vector<std::vector<std::vector<DenseMatrix<Number>>>> _sub_Knl;

  /// auxiliary matrix for scaling jacobians (optimization to avoid expensive construction/destruction)
  DenseMatrix<Number> _tmp_Ke;

  // Shape function values, gradients. second derivatives
  VariablePhiValue _phi;
  VariablePhiGradient _grad_phi;
  VariablePhiSecond _second_phi;

  VariablePhiValue _phi_face;
  VariablePhiGradient _grad_phi_face;
  VariablePhiSecond _second_phi_face;

  VariablePhiValue _phi_neighbor;
  VariablePhiGradient _grad_phi_neighbor;
  VariablePhiSecond _second_phi_neighbor;

  VariablePhiValue _phi_face_neighbor;
  VariablePhiGradient _grad_phi_face_neighbor;
  VariablePhiSecond _second_phi_face_neighbor;

  // Shape function values, gradients, second derivatives
  VectorVariablePhiValue _vector_phi;
  VectorVariablePhiGradient _vector_grad_phi;
  VectorVariablePhiSecond _vector_second_phi;
  VectorVariablePhiCurl _vector_curl_phi;
  VectorVariablePhiDivergence _vector_div_phi;

  VectorVariablePhiValue _vector_phi_face;
  VectorVariablePhiGradient _vector_grad_phi_face;
  VectorVariablePhiSecond _vector_second_phi_face;
  VectorVariablePhiCurl _vector_curl_phi_face;
  VectorVariablePhiDivergence _vector_div_phi_face;

  VectorVariablePhiValue _vector_phi_neighbor;
  VectorVariablePhiGradient _vector_grad_phi_neighbor;
  VectorVariablePhiSecond _vector_second_phi_neighbor;
  VectorVariablePhiCurl _vector_curl_phi_neighbor;
  VectorVariablePhiDivergence _vector_div_phi_neighbor;

  VectorVariablePhiValue _vector_phi_face_neighbor;
  VectorVariablePhiGradient _vector_grad_phi_face_neighbor;
  VectorVariablePhiSecond _vector_second_phi_face_neighbor;
  VectorVariablePhiCurl _vector_curl_phi_face_neighbor;
  VectorVariablePhiDivergence _vector_div_phi_face_neighbor;

  class FEShapeData
  {
  public:
    VariablePhiValue _phi;
    VariablePhiGradient _grad_phi;
    VariablePhiSecond _second_phi;
    VariablePhiCurl _curl_phi;
    VariablePhiDivergence _div_phi;
  };

  class VectorFEShapeData
  {
  public:
    VectorVariablePhiValue _phi;
    VectorVariablePhiGradient _grad_phi;
    VectorVariablePhiSecond _second_phi;
    VectorVariablePhiCurl _curl_phi;
    VectorVariablePhiDivergence _div_phi;
  };

  /// Shape function values, gradients, second derivatives for each FE type
  mutable std::map<FEType, std::unique_ptr<FEShapeData>> _fe_shape_data;
  mutable std::map<FEType, std::unique_ptr<FEShapeData>> _fe_shape_data_face;
  mutable std::map<FEType, std::unique_ptr<FEShapeData>> _fe_shape_data_neighbor;
  mutable std::map<FEType, std::unique_ptr<FEShapeData>> _fe_shape_data_face_neighbor;
  mutable std::map<FEType, std::unique_ptr<FEShapeData>> _fe_shape_data_lower;
  mutable std::map<FEType, std::unique_ptr<FEShapeData>> _fe_shape_data_dual_lower;

  /// Shape function values, gradients, second derivatives for each vector FE type
  mutable std::map<FEType, std::unique_ptr<VectorFEShapeData>> _vector_fe_shape_data;
  mutable std::map<FEType, std::unique_ptr<VectorFEShapeData>> _vector_fe_shape_data_face;
  mutable std::map<FEType, std::unique_ptr<VectorFEShapeData>> _vector_fe_shape_data_neighbor;
  mutable std::map<FEType, std::unique_ptr<VectorFEShapeData>> _vector_fe_shape_data_face_neighbor;
  mutable std::map<FEType, std::unique_ptr<VectorFEShapeData>> _vector_fe_shape_data_lower;
  mutable std::map<FEType, std::unique_ptr<VectorFEShapeData>> _vector_fe_shape_data_dual_lower;

  mutable std::map<FEType, ADTemplateVariablePhiGradient<Real>> _ad_grad_phi_data;
  mutable std::map<FEType, ADTemplateVariablePhiGradient<RealVectorValue>> _ad_vector_grad_phi_data;
  mutable std::map<FEType, ADTemplateVariablePhiGradient<Real>> _ad_grad_phi_data_face;
  mutable std::map<FEType, ADTemplateVariablePhiGradient<RealVectorValue>>
      _ad_vector_grad_phi_data_face;
  /// Whether any object needs the AD face shape function gradients. Computing them on a displaced
  /// mesh propagates the displacement derivatives of the face map into every shape function
  /// gradient, which is expensive and unnecessary when only values and normals are used.
  mutable bool _need_ad_grad_phi_face = false;
  /// Whether any object needs the AD element shape function gradients
  mutable bool _need_ad_grad_phi = false;
  /// Whether any object needs the AD element JxW, quadrature points or coordinate transformation.
  /// On a displaced mesh their map carries derivatives for every element node displacement. That
  /// costs time even when no object reads them, and it needs an AD derivative size of at least the
  /// element's displacement dofs (81 on a HEX27).
  mutable bool _need_ad_volume_map = false;
  /// Whether any object needs the AD face JxW, normals, quadrature points, curvatures or coordinate
  /// transformation, which computeFaceMap provides on displaced meshes
  mutable bool _need_ad_face_map = false;

  /**
   * The residual vector tags that Assembly could possibly contribute to.
   *
   * The following variables are all indexed with this vector (i.e., index 0 in the following
   * vectors corresponds to the tag with TagID _residual_vector_tags[0]._id):
   * _sub_Re, _sub_Rn, _sub_Rl, _cached_residual_rows, _cached_residual_values,
   *
   * This index is also available in VectorTag::_type_id
   */
  const std::vector<VectorTag> & _residual_vector_tags;

  /// Values cached by calling cacheResidual() (the first vector is for TIME vs NONTIME)
  std::vector<std::vector<Real>> _cached_residual_values;

  /// Where the cached values should go (the first vector is for TIME vs NONTIME)
  std::vector<std::vector<dof_id_type>> _cached_residual_rows;

  unsigned int _max_cached_residuals;

  /// Values cached by calling cacheJacobian()
  std::vector<std::vector<Real>> _cached_jacobian_values;
  /// Row where the corresponding cached value should go
  std::vector<std::vector<dof_id_type>> _cached_jacobian_rows;
  /// Column where the corresponding cached value should go
  std::vector<std::vector<dof_id_type>> _cached_jacobian_cols;

  unsigned int _max_cached_jacobians;

  /// Will be true if our preconditioning matrix is a block-diagonal matrix.  Which means that we can take some shortcuts.
  bool _block_diagonal_matrix;
  /// An flag array Indiced by variable index to show if there is no component-wise
  /// coupling for the variable.
  std::vector<bool> _component_block_diagonal;

  /// Temporary work vector to keep from reallocating it
  std::vector<dof_id_type> _temp_dof_indices;

  /// Temporary work data for reinitAtPhysical()
  std::vector<Point> _temp_reference_points;

  /// The AD map of the current element. A face reinit evaluates it at the face quadrature points
  /// for the AD face shape function gradients.
  ADElemMap _ad_elem_map;

  /// AD face tangents and second derivatives, used by computeFaceMap
  std::vector<VectorValue<ADReal>> _ad_face_dxyzdxi_map;
  std::vector<VectorValue<ADReal>> _ad_face_dxyzdeta_map;
  std::vector<VectorValue<ADReal>> _ad_d2xyzdxi2_map;
  std::vector<VectorValue<ADReal>> _ad_d2xyzdxideta_map;
  std::vector<VectorValue<ADReal>> _ad_d2xyzdeta2_map;

  MooseArray<ADReal> _ad_JxW_face;
  MooseArray<VectorValue<ADReal>> _ad_normals;
  MooseArray<VectorValue<ADReal>> _ad_q_points_face;
  MooseArray<Real> _curvatures;
  MooseArray<ADReal> _ad_curvatures;

  /**
   * Container of displacement numbers and directions
   */
  std::vector<std::pair<unsigned int, unsigned short>> _disp_numbers_and_directions;

  /// The positions of the nodes of the element passed to computeADElemNodePoints
  std::vector<VectorValue<ADReal>> _ad_elem_node_points;
  /// Working vectors for computeADElemNodePoints
  std::vector<dof_id_type> _ad_elem_disp_dof_indices;
  std::vector<Number> _ad_elem_disp_unit_soln;
  std::vector<Number> _ad_elem_disp_nodal_soln;

  mutable bool _calculate_xyz;
  mutable bool _calculate_face_xyz;
  mutable bool _calculate_curvatures;

  /// Whether to calculate coord with AD. This will only be set to \p true if a consumer calls
  /// adCoordTransformation()
  mutable bool _calculate_ad_coord;

  mutable std::set<FEType> _need_second_derivative;
  mutable std::set<FEType> _need_second_derivative_neighbor;
  mutable std::set<FEType> _need_curl;
  mutable std::set<FEType> _need_div;
  mutable std::set<FEType> _need_face_div;
  mutable std::set<FEType> _need_neighbor_div;
  mutable std::set<FEType> _need_face_neighbor_div;

  /// In place side element builder for _current_side_elem
  libMesh::ElemSideBuilder _current_side_elem_builder;
  /// In place side element builder for _current_neighbor_side_elem
  libMesh::ElemSideBuilder _current_neighbor_side_elem_builder;
  /// In place side element builder for computeFaceMap()
  libMesh::ElemSideBuilder _compute_face_map_side_elem_builder;

  const Elem * _msm_elem = nullptr;

  /// Compute the AD shape function values \p ad_phi at quadrature points that move in the
  /// physical direction \p shift, from the Real values and physical gradients in \p fesd
  static void computeADMortarPhi(const FEShapeData & fesd,
                                 const MooseArray<ADRealVectorValue> & shift,
                                 MooseArray<std::vector<ADReal>> & ad_phi);

  /// Compute the AD shape function values of every requested type in \p ad_phi
  static void computeADMortarPhis(const std::map<FEType, std::unique_ptr<FEShapeData>> & shape_data,
                                  const MooseArray<ADRealVectorValue> & shift,
                                  std::map<FEType, MooseArray<std::vector<ADReal>>> & ad_phi);

  /// Compute the AD shape function values and AD quadrature points of the current mortar segment
  /// on the primary element, from its face neighbor reinit
  void reinitADMortarPrimary();

  /// The body of both reinitDual() overloads
  template <bool is_ad>
  void reinitDualImpl(const Elem * elem,
                      const std::vector<Moose::GenericType<Point, is_ad>> & pts,
                      const std::vector<GenericReal<is_ad>> & JxW,
                      bool lm_inactive);

  /// Whether the displacement derivatives of the current mortar segment geometry are set
  bool _mortar_segment_geometry_derivatives = false;
  /// The physical displacement derivatives of the mortar segment quadrature points that come from
  /// the motion of their reference coordinates on the secondary and primary faces (zero values)
  MooseArray<ADRealVectorValue> _mortar_qp_shift_secondary;
  MooseArray<ADRealVectorValue> _mortar_qp_shift_primary;
  /// AD quadrature points of the current mortar segment on the secondary and primary faces
  MooseArray<ADPoint> _ad_q_points_mortar_secondary;
  MooseArray<ADPoint> _ad_q_points_mortar_primary;
  /// The AD map of the current mortar segment
  ADElemMap _ad_msm_map;
  /// AD JxW and coordinate transformation of the current mortar segment
  MooseArray<ADReal> _ad_JxW_msm;
  MooseArray<ADReal> _ad_coord_msm;
  /// AD shape function values at the current mortar segment quadrature points, keyed by the
  /// types requested with needADMortarPhi()
  mutable std::map<FEType, MooseArray<std::vector<ADReal>>> _ad_mortar_phi_face;
  mutable std::map<FEType, MooseArray<std::vector<ADReal>>> _ad_mortar_phi_face_neighbor;
  mutable std::map<FEType, MooseArray<std::vector<ADReal>>> _ad_mortar_phi_lower;
  /// AD dual coefficients over the current secondary face and dual values on its current segment
  std::map<FEType, ADDenseMatrix> _ad_mortar_dual_coeff;
  mutable std::map<FEType, MooseArray<std::vector<ADReal>>> _ad_mortar_phi_dual_lower;

  /// A working vector to avoid repeated heap allocations when caching residuals that must have
  /// libMesh-level constraints (hanging nodes, periodic bcs) applied to them. This stores local
  /// residual values
  DenseVector<Number> _element_vector;

  /// A working matrix to avoid repeated heap allocations when caching Jacobians that must have
  /// libMesh-level constraints (hanging nodes, periodic bcs) applied to them. This stores local
  /// Jacobian values
  DenseMatrix<Number> _element_matrix;

  /// Working vectors to avoid repeated heap allocations when caching residuals/Jacobians that must
  /// have libMesh-level constraints (hanging nodes, periodic bcs) applied to them. These are for
  /// storing the dof indices
  std::vector<dof_id_type> _row_indices, _column_indices;

  /// Whether helper FEs have been prepared for p-refinement
  bool _prepared_for_p_refinement;

  /// The current reference points on the neighbor element
  std::vector<Point> _current_neighbor_ref_points;
};

inline const MooseArray<ADReal> &
Assembly::adCoordTransformation() const
{
  // Coord values for non-cartesian coordinate systems are functions of the locations of the
  // quadrature points in physical space. We also have no way of knowing whether this was called
  // from a volumetric or face object so we should set both volumetric and face xyz to true
  _calculate_xyz = true;
  _calculate_face_xyz = true;
  _need_ad_volume_map = true;
  _need_ad_face_map = true;

  _calculate_ad_coord = true;
  return _ad_coord;
}

template <typename OutputType>
const typename OutputTools<OutputType>::VariablePhiValue &
Assembly::fePhiLower(FEType type) const
{
  buildLowerDFE(type);
  return _fe_shape_data_lower[type]->_phi;
}

template <typename OutputType>
const typename OutputTools<OutputType>::VariablePhiValue &
Assembly::feDualPhiLower(FEType type) const
{
  buildLowerDDualFE(type);
  return _fe_shape_data_dual_lower[type]->_phi;
}

template <typename OutputType>
const typename OutputTools<OutputType>::VariablePhiGradient &
Assembly::feGradPhiLower(FEType type) const
{
  buildLowerDFE(type);
  return _fe_shape_data_lower[type]->_grad_phi;
}

template <typename OutputType>
const typename OutputTools<OutputType>::VariablePhiGradient &
Assembly::feGradDualPhiLower(FEType type) const
{
  buildLowerDDualFE(type);
  return _fe_shape_data_dual_lower[type]->_grad_phi;
}

template <>
inline const ADTemplateVariablePhiGradient<RealVectorValue> &
Assembly::feADGradPhi<RealVectorValue>(FEType type) const
{
  return _ad_vector_grad_phi_data[type];
}

template <>
inline const ADTemplateVariablePhiGradient<RealVectorValue> &
Assembly::feADGradPhiFace<RealVectorValue>(FEType type) const
{
  return _ad_vector_grad_phi_data_face[type];
}

template <>
const typename OutputTools<VectorValue<Real>>::VariablePhiValue &
Assembly::fePhi<VectorValue<Real>>(FEType type) const;

template <>
const typename OutputTools<VectorValue<Real>>::VariablePhiGradient &
Assembly::feGradPhi<VectorValue<Real>>(FEType type) const;

template <>
const typename OutputTools<VectorValue<Real>>::VariablePhiSecond &
Assembly::feSecondPhi<VectorValue<Real>>(FEType type) const;

template <>
const typename OutputTools<VectorValue<Real>>::VariablePhiValue &
Assembly::fePhiLower<VectorValue<Real>>(FEType type) const;

template <>
const typename OutputTools<VectorValue<Real>>::VariablePhiValue &
Assembly::feDualPhiLower<VectorValue<Real>>(FEType type) const;

template <>
const typename OutputTools<VectorValue<Real>>::VariablePhiGradient &
Assembly::feGradPhiLower<VectorValue<Real>>(FEType type) const;

template <>
const typename OutputTools<VectorValue<Real>>::VariablePhiGradient &
Assembly::feGradDualPhiLower<VectorValue<Real>>(FEType type) const;

template <>
const typename OutputTools<VectorValue<Real>>::VariablePhiValue &
Assembly::fePhiFace<VectorValue<Real>>(FEType type) const;

template <>
const typename OutputTools<VectorValue<Real>>::VariablePhiGradient &
Assembly::feGradPhiFace<VectorValue<Real>>(FEType type) const;

template <>
const typename OutputTools<VectorValue<Real>>::VariablePhiSecond &
Assembly::feSecondPhiFace<VectorValue<Real>>(FEType type) const;

template <>
const typename OutputTools<VectorValue<Real>>::VariablePhiValue &
Assembly::fePhiNeighbor<VectorValue<Real>>(FEType type) const;

template <>
const typename OutputTools<VectorValue<Real>>::VariablePhiGradient &
Assembly::feGradPhiNeighbor<VectorValue<Real>>(FEType type) const;

template <>
const typename OutputTools<VectorValue<Real>>::VariablePhiSecond &
Assembly::feSecondPhiNeighbor<VectorValue<Real>>(FEType type) const;

template <>
const typename OutputTools<VectorValue<Real>>::VariablePhiValue &
Assembly::fePhiFaceNeighbor<VectorValue<Real>>(FEType type) const;

template <>
const typename OutputTools<VectorValue<Real>>::VariablePhiGradient &
Assembly::feGradPhiFaceNeighbor<VectorValue<Real>>(FEType type) const;

template <>
const typename OutputTools<VectorValue<Real>>::VariablePhiSecond &
Assembly::feSecondPhiFaceNeighbor<VectorValue<Real>>(FEType type) const;

template <>
const typename OutputTools<VectorValue<Real>>::VariablePhiCurl &
Assembly::feCurlPhi<VectorValue<Real>>(FEType type) const;

template <>
const typename OutputTools<VectorValue<Real>>::VariablePhiCurl &
Assembly::feCurlPhiFace<VectorValue<Real>>(FEType type) const;

template <>
const typename OutputTools<VectorValue<Real>>::VariablePhiCurl &
Assembly::feCurlPhiNeighbor<VectorValue<Real>>(FEType type) const;

template <>
const typename OutputTools<VectorValue<Real>>::VariablePhiCurl &
Assembly::feCurlPhiFaceNeighbor<VectorValue<Real>>(FEType type) const;

template <>
const typename OutputTools<VectorValue<Real>>::VariablePhiDivergence &
Assembly::feDivPhi<VectorValue<Real>>(FEType type) const;

template <>
const typename OutputTools<VectorValue<Real>>::VariablePhiDivergence &
Assembly::feDivPhiFace<VectorValue<Real>>(FEType type) const;

template <>
const typename OutputTools<VectorValue<Real>>::VariablePhiDivergence &
Assembly::feDivPhiNeighbor<VectorValue<Real>>(FEType type) const;

template <>
const typename OutputTools<VectorValue<Real>>::VariablePhiDivergence &
Assembly::feDivPhiFaceNeighbor<VectorValue<Real>>(FEType type) const;

template <>
inline const ADTemplateVariablePhiGradient<RealVectorValue> &
Assembly::adGradPhi<RealVectorValue>(const MooseVariableFE<RealVectorValue> & v) const
{
  _need_ad_grad_phi = true;
  return _ad_vector_grad_phi_data.at(v.feType());
}

template <typename Residuals, typename Indices>
void
Assembly::cacheResiduals(const Residuals & residuals,
                         const Indices & input_row_indices,
                         const Real scaling_factor,
                         LocalDataKey,
                         const std::set<TagID> & vector_tags)
{
  mooseAssert(residuals.size() == input_row_indices.size(),
              "The number of residuals should match the number of dof indices");
  mooseAssert(residuals.size() >= 1, "Why you calling me with no residuals?");

  if (!computingResidual() || vector_tags.empty())
    return;

  // A single row needs no constraining unless its dof is constrained (e.g. by a periodic boundary,
  // a hanging node, or a user constraint), in which case its residual must be distributed to the
  // constraining dofs
  if (residuals.size() == 1 && !_dof_map.is_constrained_dof(input_row_indices[0]))
  {
    // No constraining is required. (This is likely a finite volume computation if we only have a
    // single dof)
    cacheResidualsWithoutConstraints(
        residuals, input_row_indices, scaling_factor, LocalDataKey{}, vector_tags);
    return;
  }

  // Need to make a copy because we might modify this in constrain_element_vector
  _row_indices.assign(input_row_indices.begin(), input_row_indices.end());

  _element_vector.resize(_row_indices.size());
  for (const auto i : index_range(_row_indices))
    _element_vector(i) = MetaPhysicL::raw_value(residuals[i]) * scaling_factor;

  // At time of writing, this method doesn't do anything with the asymmetric_constraint_rows
  // argument, but we set it to false to be consistent with processLocalResidual
  _dof_map.constrain_element_vector(
      _element_vector, _row_indices, /*asymmetric_constraint_rows=*/false);

  for (const auto i : index_range(_row_indices))
    cacheResidual(_row_indices[i], _element_vector(i), vector_tags);
}

template <typename Residuals, typename Indices>
void
Assembly::cacheResidualsWithoutConstraints(const Residuals & residuals,
                                           const Indices & row_indices,
                                           const Real scaling_factor,
                                           LocalDataKey,
                                           const std::set<TagID> & vector_tags)
{
  mooseAssert(residuals.size() == row_indices.size(),
              "The number of residuals should match the number of dof indices");
  mooseAssert(residuals.size() >= 1, "Why you calling me with no residuals?");

  if (computingResidual() && !vector_tags.empty())
    for (const auto i : index_range(row_indices))
      cacheResidual(
          row_indices[i], MetaPhysicL::raw_value(residuals[i]) * scaling_factor, vector_tags);
}

template <typename Residuals, typename Indices>
void
Assembly::cacheJacobian(const Residuals & residuals,
                        const Indices & input_row_indices,
                        const Real scaling_factor,
                        LocalDataKey,
                        const std::set<TagID> & matrix_tags)
{
  if (!computingJacobian() || matrix_tags.empty())
    return;

  // A single row needs no constraining unless its dof or one of its column dofs is constrained, in
  // which case its entries must be distributed to the constraining rows and columns
  const auto & single_row_dofs = residuals[0].derivatives().nude_indices();
  if (residuals.size() == 1 && !_dof_map.is_constrained_dof(input_row_indices[0]) &&
      std::none_of(single_row_dofs.begin(),
                   single_row_dofs.end(),
                   [this](const auto dof) { return _dof_map.is_constrained_dof(dof); }))
  {
    // No constraining is required. (This is likely a finite volume computation if we only have a
    // single dof)
    cacheJacobianWithoutConstraints(
        residuals, input_row_indices, scaling_factor, LocalDataKey{}, matrix_tags);
    return;
  }

  const auto & compare_dofs = residuals[0].derivatives().nude_indices();
#ifndef NDEBUG
  auto compare_dofs_set = std::set<dof_id_type>(compare_dofs.begin(), compare_dofs.end());

  for (const auto i : make_range(decltype(residuals.size())(1), residuals.size()))
  {
    const auto & residual = residuals[i];
    auto current_dofs_set = std::set<dof_id_type>(residual.derivatives().nude_indices().begin(),
                                                  residual.derivatives().nude_indices().end());
    mooseAssert(compare_dofs_set == current_dofs_set,
                "We're going to see whether the dof sets are the same. IIRC the degree of freedom "
                "dependence (as indicated by the dof index set held by the ADReal) has to be the "
                "same for every residual passed to this method otherwise constrain_element_matrix "
                "will not work.");
  }
#endif
  _column_indices.assign(compare_dofs.begin(), compare_dofs.end());

  // If there's no derivatives then there is nothing to do. Moreover, if we pass zero size column
  // indices to constrain_element_matrix then we will potentially get errors out of BLAS
  if (!_column_indices.size())
    return;

  // Need to make a copy because we might modify this in constrain_element_matrix
  _row_indices.assign(input_row_indices.begin(), input_row_indices.end());

  _element_matrix.resize(_row_indices.size(), _column_indices.size());
  for (const auto i : index_range(_row_indices))
  {
    const auto & sparse_derivatives = residuals[i].derivatives();

    for (const auto j : index_range(_column_indices))
      _element_matrix(i, j) = sparse_derivatives[_column_indices[j]] * scaling_factor;
  }

  _dof_map.constrain_element_matrix(_element_matrix, _row_indices, _column_indices);

  for (const auto i : index_range(_row_indices))
    for (const auto j : index_range(_column_indices))
      cacheJacobian(_row_indices[i], _column_indices[j], _element_matrix(i, j), {}, matrix_tags);
}

template <typename Residuals, typename Indices>
void
Assembly::cacheJacobianWithoutConstraints(const Residuals & residuals,
                                          const Indices & row_indices,
                                          const Real scaling_factor,
                                          LocalDataKey,
                                          const std::set<TagID> & matrix_tags)
{
  mooseAssert(residuals.size() == row_indices.size(),
              "The number of residuals should match the number of dof indices");
  mooseAssert(residuals.size() >= 1, "Why you calling me with no residuals?");

  if (!computingJacobian() || matrix_tags.empty())
    return;

  for (const auto i : index_range(row_indices))
  {
    const auto row_index = row_indices[i];

    const auto & sparse_derivatives = residuals[i].derivatives();
    const auto & column_indices = sparse_derivatives.nude_indices();
    const auto & raw_derivatives = sparse_derivatives.nude_data();

    for (std::size_t j = 0; j < column_indices.size(); ++j)
      cacheJacobian(
          row_index, column_indices[j], raw_derivatives[j] * scaling_factor, {}, matrix_tags);
  }
}

inline const Real &
Assembly::lowerDElemVolume() const
{
  _need_lower_d_elem_volume = true;
  return _current_lower_d_elem_volume;
}

inline const Real &
Assembly::neighborLowerDElemVolume() const
{
  _need_neighbor_lower_d_elem_volume = true;
  return _current_neighbor_lower_d_elem_volume;
}

inline void
Assembly::assignDisplacements(
    std::vector<std::pair<unsigned int, unsigned short>> && disp_numbers_and_directions)
{
  _disp_numbers_and_directions = std::move(disp_numbers_and_directions);
}

inline void
Assembly::setCurrentLowerDElem(const Elem * const lower_d_elem)
{
  _current_lower_d_elem = lower_d_elem;
}
