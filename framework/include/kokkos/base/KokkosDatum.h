//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosTypes.h"
#include "KokkosAssembly.h"
#include "KokkosFESystem.h"
#include "KokkosVariable.h"
#include "KokkosDeformation.h"
#include "KokkosDenseADReal.h"

namespace Moose::Kokkos
{

/**
 * Generic datum class containing geometric information related to the mesh. This is a base class
 * for derived datum classes for both finite volume and finite element system assembly.
 */
class MeshDatum
{
public:
  /**
   * Constructor
   * @param elem The contiguous element ID
   * @param side The element side index, or \p libMesh::invalid_uint for element-only data
   * @param mesh The Kokkos mesh
   */
  KOKKOS_FUNCTION
  MeshDatum(ContiguousElementID elem, const unsigned int side, const Mesh & mesh);

  /**
   * Get the Kokkos mesh
   * @returns The Kokkos mesh
   */
  KOKKOS_FUNCTION const Mesh & mesh() const { return _mesh; }

  /**
   * Get the element information object
   * @returns The element information object
   */
  KOKKOS_FUNCTION const ElementInfo & elem() const { return _elem; }

  /**
   * Get the contiguous element ID
   * @returns The contiguous element ID
   */
  KOKKOS_FUNCTION ContiguousElementID elemID() const { return _elem.id; }

  /**
   * Get whether the current side has a neighbor
   * @returns Whether the current side has a neighbor
   */
  KOKKOS_FUNCTION bool hasNeighbor() const;

  /**
   * Get the neighbor element information object
   * @returns The neighbor element information object. If there is no neighbor or if this datum is
   * not meant to represent face data, then this will point to a default constructed \p ElementInfo
   * whose data members represent invalid state (e.g. hold \p invalid_uint, \p invalid_id like
   * values)
   */
  KOKKOS_FUNCTION const ElementInfo & neighbor() const { return _neighbor; }

  /**
   * Get the contiguous neighbor element ID
   * @returns The contiguous neighbor element ID or \p libMesh::DofObject::invalid_id
   */
  KOKKOS_FUNCTION ContiguousElementID neighborID() const { return _neighbor.id; }

  /**
   * Get the side index
   * @returns The side index
   */
  KOKKOS_FUNCTION unsigned int side() const { return _side; }

  /**
   * Get whether the current datum is on a side
   * @returns Whether the current datum is on a side
   */
  KOKKOS_FUNCTION bool isSide() const { return _side != libMesh::invalid_uint; }

  /**
   * Get the contiguous subdomain ID
   * @returns The contiguous subdomain ID
   */
  KOKKOS_FUNCTION ContiguousSubdomainID subdomain() const { return _elem.subdomain; }

  /**
   * Get the contiguous neighbor subdomain ID
   * @returns The contiguous neighbor subdomain ID
   */
  KOKKOS_FUNCTION ContiguousSubdomainID neighborSubdomain() const { return _neighbor.subdomain; }

protected:
  /**
   * Get the neighbor element information object for an element side
   * @param elem The contiguous element ID
   * @param side The side index
   * @param mesh The Kokkos mesh
   * @returns The neighbor element information object, or a default \p ElementInfo (a default
   *          constructed \p ElementInfo's data members all represent invalid state) when \p elem is
   *          \p libMesh::DofObject::invalid_id, \p side is \p libMesh::invalid_uint, or the Kokkos
   *          mesh has no contiguous neighbor ID for the side. The latter includes exterior
   *          boundary sides with no libMesh neighbor and sides whose libMesh neighbor is
   *          \p libMesh::remote_elem. Off-process neighbors present as ghost elements have
   *          contiguous IDs and return their \p ElementInfo.
   */
  static KOKKOS_FUNCTION ElementInfo neighborInfo(ContiguousElementID elem,
                                                  const unsigned int side,
                                                  const Mesh & mesh);

  /**
   * Reference to the Kokkos mesh
   */
  const Mesh & _mesh;

  /**
   * Current element information object
   */
  const ElementInfo _elem;

  /**
   * Current side index
   */
  const unsigned int _side = libMesh::invalid_uint;

  /**
   * Current neighbor element information object
   */
  const ElementInfo _neighbor;
};

KOKKOS_FUNCTION inline MeshDatum::MeshDatum(ContiguousElementID elem,
                                            const unsigned int side,
                                            const Mesh & mesh)
  : _mesh(mesh),
    _elem(elem != libMesh::DofObject::invalid_id ? _mesh.getElementInfo(elem) : ElementInfo{}),
    _side(side),
    _neighbor(neighborInfo(_elem.id, _side, _mesh))
{
}

KOKKOS_FUNCTION inline bool
MeshDatum::hasNeighbor() const
{
  return _neighbor.id != libMesh::DofObject::invalid_id;
}

KOKKOS_FUNCTION inline ElementInfo
MeshDatum::neighborInfo(ContiguousElementID elem, const unsigned int side, const Mesh & mesh)
{
  if (elem == libMesh::DofObject::invalid_id || side == libMesh::invalid_uint)
    return {};

  const auto neighbor = mesh.getNeighbor(elem, side);
  return neighbor == libMesh::DofObject::invalid_id ? ElementInfo{} : mesh.getElementInfo(neighbor);
}

/**
 * Device-side geometric context for finite volume kernels and boundary conditions.
 */
class FVDatum : public MeshDatum
{
public:
  /**
   * Constructor
   * @param elem The contiguous element ID
   * @param side The element side index, or \p libMesh::invalid_uint for element-only data
   * @param mesh The Kokkos mesh
   */
  KOKKOS_FUNCTION
  FVDatum(ContiguousElementID elem, const unsigned int side, const Mesh & mesh);

  /**
   * Get the centroid of the current element side
   * @pre This datum represents a valid side of a locally owned element.
   * @returns The side centroid
   */
  KOKKOS_FUNCTION Real3 faceCentroid() const { return _mesh.getSideCentroid(_elem.id, _side); }

  /**
   * Get the outward unit normal of the current element side
   * @pre This datum represents a valid side of a locally owned element.
   * @returns The side normal
   */
  KOKKOS_FUNCTION Real3 faceNormal() const { return _mesh.getSideNormal(_elem.id, _side); }

  /**
   * Get the distance from the current element centroid to its neighbor centroid
   * @pre This datum represents a side of a locally owned element with a neighbor.
   * @returns The element-centroid to neighbor-centroid distance
   */
  KOKKOS_FUNCTION Real faceDCNMag() const
  {
    return _mesh.getElementCentroidToNeighborCentroidDistance(_elem.id, _side);
  }

  /**
   * Get the distance from the current element centroid to the current side centroid
   * @pre This datum represents a valid side of a locally owned element.
   * @returns The element-centroid to side-centroid distance
   */
  KOKKOS_FUNCTION Real faceDCFMag() const
  {
    return _mesh.getElementCentroidToSideCentroidDistance(_elem.id, _side);
  }

  /**
   * Get the coordinate-weighted area of the current element side
   * @pre This datum represents a valid side of a locally owned element.
   * @returns The side area including the coordinate transformation factor
   */
  KOKKOS_FUNCTION Real faceArea() const { return _mesh.getSideArea(_elem.id, _side); }

  /**
   * Get the current element centroid
   * @pre The current element is locally owned.
   * @returns The element centroid
   */
  KOKKOS_FUNCTION Real3 elementCentroid() const { return _mesh.getElementCentroid(_elem.id); }

  /**
   * Get the coordinate-weighted current element volume
   * @pre The current element is locally owned.
   * @returns The element volume including the coordinate transformation factor
   */
  KOKKOS_FUNCTION Real elementVolume() const { return _mesh.getElementVolume(_elem.id); }
};

KOKKOS_FUNCTION inline FVDatum::FVDatum(ContiguousElementID elem,
                                        const unsigned int side,
                                        const Mesh & mesh)
  : MeshDatum(elem, side, mesh)
{
}

/**
 * The Kokkos object that holds thread-private data in the parallel operations of any Kokkos object
 */
class Datum : public MeshDatum
{
public:
  /**
   * Constructor for element and side data
   * @param elem The contiguous element ID of the current thread
   * @param side The side index of the current thread
   * @param assembly The Kokkos assembly
   * @param systems The Kokkos systems
   * @param deformation The deformation that poses the geometry
   */
  KOKKOS_FUNCTION
  Datum(const ContiguousElementID elem,
        const unsigned int side,
        const Assembly & assembly,
        const Array<FESystem> & systems,
        const Deformation & deformation);
  /**
   * Constructor for element and side data of a loop compiled for one configuration. The
   * instantiation on the reference configuration compiles out the composition of the deformation
   * gradient into the geometry.
   * @param elem The contiguous element ID of the current thread
   * @param side The side index of the current thread
   * @param assembly The Kokkos assembly
   * @param systems The Kokkos systems
   * @param deformation The deformation that poses the geometry
   * @tparam displaced Whether the configuration is the current configuration
   */
  template <bool displaced>
  KOKKOS_FUNCTION Datum(const ContiguousElementID elem,
                        const unsigned int side,
                        const Assembly & assembly,
                        const Array<FESystem> & systems,
                        const Deformation & deformation,
                        std::bool_constant<displaced>)
    : Datum(elem, side, assembly, systems, deformation, displaced)
  {
    KOKKOS_ASSERT(displaced == deformation.displaced());
  }

  /**
   * Constructor for node data
   * @param node The contiguous node ID of the current thread
   * @param assembly The Kokkos assembly
   * @param systems The Kokkos systems
   * @param deformation The deformation that poses the geometry
   */
  KOKKOS_FUNCTION
  Datum(const ContiguousNodeID node,
        const Assembly & assembly,
        const Array<FESystem> & systems,
        const Deformation & deformation);
  /**
   * Constructor for node data of a loop compiled for one configuration. The instantiation on the
   * reference configuration compiles out the displacement of the node.
   * @param node The contiguous node ID of the current thread
   * @param assembly The Kokkos assembly
   * @param systems The Kokkos systems
   * @param deformation The deformation that poses the geometry
   * @tparam displaced Whether the configuration is the current configuration
   */
  template <bool displaced>
  KOKKOS_FUNCTION Datum(const ContiguousNodeID node,
                        const Assembly & assembly,
                        const Array<FESystem> & systems,
                        const Deformation & deformation,
                        std::bool_constant<displaced>)
    : Datum(node, assembly, systems, deformation, displaced)
  {
    KOKKOS_ASSERT(displaced == deformation.displaced());
  }

  /**
   * Get the Kokkos assembly
   * @returns The Kokkos assembly
   */
  KOKKOS_FUNCTION const Assembly & assembly() const { return _assembly; }

  /**
   * Get the Kokkos system
   * @param sys The system number
   * @returns The Kokkos system
   */
  KOKKOS_FUNCTION const FESystem & system(unsigned int sys) const { return _systems[sys]; }

  /**
   * Get the extra element ID
   * @param index The extra element ID index
   * @returns The extra element ID
   */
  KOKKOS_FUNCTION dof_id_type extraElemID(unsigned int index) const
  {
    return isNodal() ? libMesh::DofObject::invalid_id : _mesh.getExtraElementID(_elem.id, index);
  }

  /**
   * Get the contiguous node ID
   * @returns The contiguous node ID
   */
  KOKKOS_FUNCTION ContiguousNodeID node() const { return _node; }

  /**
   * Get the number of local quadrature points
   * @returns The number of local quadrature points
   */
  KOKKOS_FUNCTION unsigned int n_qps() const { return _n_qps; }

  /**
   * Get the starting offset into the global quadrature point index
   * @returns The starting offset
   */
  KOKKOS_FUNCTION dof_id_type qpOffset() const { return _qp_offset; }

  /**
   * Get the index into the property data storage
   * @param constant_option The property constant option
   * @param qp The local quadrature point index
   * @returns The index
   */
  KOKKOS_FUNCTION dof_id_type propertyIdx(const PropertyConstantOption constant_option,
                                          const unsigned int qp) const;

  /**
   * Get whether the current datum is on a node
   * @returns Whether the current datum is on a node
   */
  KOKKOS_FUNCTION bool isNodal() const { return _node != libMesh::DofObject::invalid_id; }

  /**
   * Get whether the a variable is defined on the current node
   * @param var The variable
   * @returns Whether the variable is defined on the current node
   */
  KOKKOS_FUNCTION bool isNodalDefined(const Variable & var) const;

  /**
   * Get the deformation that poses the geometry
   * @returns The deformation
   */
  KOKKOS_FUNCTION const Deformation & deformation() const { return _deformation; }
  /**
   * Get whether the geometry is posed on the current configuration
   * @returns Whether the geometry is posed on the current configuration
   */
  KOKKOS_FUNCTION bool displaced() const { return _displaced; }

  /**
   * Get the inverse of Jacobian matrix of the map from the reference element to the configuration
   * | dxi/dx deta/dx dzeta/dx |
   * | dxi/dy deta/dy dzeta/dy |
   * | dxi/dz deta/dz dzeta/dz |
   * @param qp The local quadrature point index
   * @returns The inverse of Jacobian matrix
   */
  KOKKOS_FUNCTION const Real33 & dxi_dx(const unsigned int qp);

  /**
   * Get the transformed Jacobian weight on the configuration
   * @param qp The local quadrature point index
   * @returns The transformed Jacobian weights
   */
  KOKKOS_FUNCTION Real JxW(const unsigned int qp);

  /**
   * Get the quadrature point coordinate on the configuration
   * @param qp The local quadrature point index
   * @returns The quadrature point coordinate
   */
  KOKKOS_FUNCTION Real3 q_point(const unsigned int qp);

  /**
   * Get the inverse of the deformation gradient, the identity on the reference configuration
   * @param qp The local quadrature point index
   * @returns The inverse of the deformation gradient
   */
  KOKKOS_FUNCTION const Real33 & F_inv(const unsigned int qp);

  /**
   * Get the gradient of the logarithm of the coordinate transform factor on the configuration,
   * which enters the variation of the volume measure under a displacement
   * @param qp The local quadrature point index
   * @returns The gradient of the logarithm of the coordinate transform factor
   */
  KOKKOS_FUNCTION const Real3 & grad_log_coord(const unsigned int qp);

  /**
   * Invalidate the cached physical transformation data. A loop that visits each quadrature point
   * once calls this per point, so the data of the previous point is dead and holds no registers.
   * The data are overwritten with constants: a loop that carries the cache across iterations then
   * carries constants, which the compiler folds, and no stale value stays live.
   */
  KOKKOS_FUNCTION void resetTransform();

  /**
   * Get the inverse of the Jacobian of the map from the reference element to the reference
   * configuration, regardless of the configuration of the Datum
   * @param qp The local quadrature point index
   * @returns The inverse of the reference map Jacobian
   */
  KOKKOS_FUNCTION const Real33 & reference_dxi_dx(const unsigned int qp);

  /**
   * Get the gradient of a variable on the configuration, evaluated from its DOF values
   * @param sys The system number of the variable
   * @param var The variable number
   * @param tag The vector tag
   * @param qp The local quadrature point index
   * @returns The gradient
   */
  KOKKOS_FUNCTION Real3 gradient(const unsigned int sys,
                                 const unsigned int var,
                                 const TagID tag,
                                 const unsigned int qp);

  /**
   * Get the gradient of a vector variable on the configuration, evaluated from its DOF values
   * @param sys The system number of the variable
   * @param var The variable number
   * @param tag The vector tag
   * @param qp The local quadrature point index
   * @returns The gradient, with rows of components
   */
  KOKKOS_FUNCTION Real33 vectorGradient(const unsigned int sys,
                                        const unsigned int var,
                                        const TagID tag,
                                        const unsigned int qp);

  /**
   * Push a gradient with respect to the reference position forward to the configuration
   * @param grad_X The gradient with respect to the reference position
   * @param qp The local quadrature point index
   * @returns The gradient on the configuration, F^{-T} grad_X
   */
  KOKKOS_FUNCTION Real3 pushForward(const Real3 & grad_X, const unsigned int qp);
  /**
   * Push the gradient of a vector field with respect to the reference position forward to the
   * configuration
   * @param grad_X The gradient with respect to the reference position, with rows of components
   * @param qp The local quadrature point index
   * @returns The gradient on the configuration, grad_X F^{-1}
   */
  KOKKOS_FUNCTION Real33 pushForward(const Real33 & grad_X, const unsigned int qp);

  /**
   * Set whether the hooks of an object are being differentiated with respect to the displacements
   * of the current configuration. The displacements move the normals and the quadrature points, so
   * reading either in this state aborts unless the object linearizes its residual in it.
   * @param flag Whether the hooks are being differentiated with respect to the displacements
   * @param normals_linearized Whether the object provides the normal Jacobian hooks
   * @param position_linearized Whether the object provides the position Jacobian hooks
   */
  KOKKOS_FUNCTION void displacementVariation(const bool flag,
                                             const bool normals_linearized,
                                             const bool position_linearized);
  /**
   * Set whether the datum belongs to a pointwise AD object on the current configuration, whose
   * quadrature point coordinates carry their displacement derivatives only as dual numbers, so
   * that reading them as plain reals aborts
   * @param flag Whether the datum belongs to a pointwise AD object on the current configuration
   */
  KOKKOS_FUNCTION void adDisplaced(const bool flag) { _ad_displaced = flag; }

protected:
  /**
   * Constructor for element and side data
   * @param elem The contiguous element ID of the current thread
   * @param side The side index of the current thread
   * @param assembly The Kokkos assembly
   * @param systems The Kokkos systems
   * @param deformation The deformation that poses the geometry
   * @param displaced Whether the configuration is the current configuration
   */
  KOKKOS_FUNCTION
  Datum(const ContiguousElementID elem,
        const unsigned int side,
        const Assembly & assembly,
        const Array<FESystem> & systems,
        const Deformation & deformation,
        const bool displaced);
  /**
   * Constructor for node data
   * @param node The contiguous node ID of the current thread
   * @param assembly The Kokkos assembly
   * @param systems The Kokkos systems
   * @param deformation The deformation that poses the geometry
   * @param displaced Whether the configuration is the current configuration
   */
  KOKKOS_FUNCTION
  Datum(const ContiguousNodeID node,
        const Assembly & assembly,
        const Array<FESystem> & systems,
        const Deformation & deformation,
        const bool displaced);

  /**
   * Get the quadrature point coordinate on the configuration, which the pointwise AD datum reads
   * on the current configuration to seed its position slots
   * @param qp The local quadrature point index
   * @returns The quadrature point coordinate
   */
  KOKKOS_FUNCTION const Real3 & current_q_point(const unsigned int qp);
  /**
   * Get the outward unit normal vector on the configuration, which only framework classes provide
   * to the objects they assemble
   * @param qp The local quadrature point index
   * @returns The normal vector
   */
  KOKKOS_FUNCTION Real3 normals(const unsigned int qp);

  friend class NormalAccessor;

  /**
   * Reference of the Kokkos assembly
   */
  const Assembly & _assembly;

  /**
   * Reference of the Kokkos systems
   */
  const Array<FESystem> & _systems;

  /**
   * Current contiguous node ID
   */
  const ContiguousNodeID _node = libMesh::DofObject::invalid_id;

  /**
   * Number of local quadrature points
   */
  const unsigned int _n_qps = 1;

  /**
   * Starting offset into the global quadrature point index
   */
  const dof_id_type _qp_offset = libMesh::DofObject::invalid_id;

  /**
   * Index for element-constant material properties
   */
  const dof_id_type _elem_property_idx = libMesh::DofObject::invalid_id;

  /**
   * Deformation that poses the geometry
   */
  const Deformation & _deformation;

private:
  /**
   * Whether the configuration is the current configuration. A loop compiled for one configuration
   * sets it to a constant, so that its reference instantiation compiles out the displaced geometry.
   */
  const bool _displaced;

  /**
   * Compute and cache the physical transformation data
   * @param qp The local quadrature point index
   */
  KOKKOS_FUNCTION void reinitTransform(const unsigned int qp);

  /**
   * Cached quadrature point index for checking whether the physical transformation data should be
   * recomputed
   */
  unsigned int _cached_qp = libMesh::invalid_uint;
  /**
   * Cached physical transformation data
   */
  ///@{
  Real33 _dxi_dx;
  Real _JxW;
  Real3 _xyz;
  Real3 _normal;
  Real33 _F_inv;
  Real3 _grad_log_coord;
  ///@}
  /// Cached inverse of the Jacobian of the map to the reference configuration
  Real33 _reference_dxi_dx;
  /**
   * Whether the hooks of an object are being differentiated with respect to the displacements
   */
  bool _displacement_variation = false;
  /**
   * Whether the object being differentiated provides the normal Jacobian hooks
   */
  bool _normals_linearized = false;
  /**
   * Whether the object being differentiated provides the position Jacobian hooks
   */
  bool _position_linearized = false;
  /**
   * Whether the datum belongs to a pointwise AD object on the current configuration, whose
   * quadrature point coordinates carry their displacement derivatives only as dual numbers
   */
  bool _ad_displaced = false;
};

KOKKOS_FUNCTION inline Datum::Datum(const ContiguousElementID elem,
                                    const unsigned int side,
                                    const Assembly & assembly,
                                    const Array<FESystem> & systems,
                                    const Deformation & deformation)
  : Datum(elem, side, assembly, systems, deformation, deformation.displaced())
{
}

KOKKOS_FUNCTION inline Datum::Datum(const ContiguousElementID elem,
                                    const unsigned int side,
                                    const Assembly & assembly,
                                    const Array<FESystem> & systems,
                                    const Deformation & deformation,
                                    const bool displaced)
  : MeshDatum(elem, side, assembly.kokkosMesh()),
    _assembly(assembly),
    _systems(systems),
    _n_qps(!isSide() ? assembly.getNumQps(_elem) : assembly.getNumFaceQps(_elem, side)),
    _qp_offset(!isSide() ? assembly.getQpOffset(_elem) : assembly.getQpFaceOffset(_elem, side)),
    _elem_property_idx(!isSide() ? _elem.id - _mesh.getStartingContiguousElementID(_elem.subdomain)
                                 : assembly.getElemFacePropertyIndex(_elem, _side)),
    _deformation(deformation),
    _displaced(displaced)
{
}

KOKKOS_FUNCTION inline Datum::Datum(const ContiguousNodeID node,
                                    const Assembly & assembly,
                                    const Array<FESystem> & systems,
                                    const Deformation & deformation)
  : Datum(node, assembly, systems, deformation, deformation.displaced())
{
}

KOKKOS_FUNCTION inline Datum::Datum(const ContiguousNodeID node,
                                    const Assembly & assembly,
                                    const Array<FESystem> & systems,
                                    const Deformation & deformation,
                                    const bool displaced)
  : MeshDatum(libMesh::DofObject::invalid_id, libMesh::invalid_uint, assembly.kokkosMesh()),
    _assembly(assembly),
    _systems(systems),
    _node(node),
    _deformation(deformation),
    _displaced(displaced)
{
}

KOKKOS_FUNCTION inline dof_id_type
Datum::propertyIdx(const PropertyConstantOption constant_option, const unsigned int qp) const
{
  dof_id_type idx = 0;

  if (constant_option == PropertyConstantOption::NONE)
    idx = _qp_offset + qp;
  else if (constant_option == PropertyConstantOption::ELEMENT)
    idx = _elem_property_idx;

  return idx;
}

KOKKOS_FUNCTION inline bool
Datum::isNodalDefined(const Variable & var) const
{
  if (!isNodal() || !var.nodal())
    return false;

  return _systems[var.sys()].isNodalDefined(_node, var.var());
}

KOKKOS_FUNCTION inline const Real33 &
Datum::dxi_dx(const unsigned int qp)
{
  if (!isNodal())
    reinitTransform(qp);
  else
    _dxi_dx.identity(_assembly.getDimension());

  return _dxi_dx;
}

KOKKOS_FUNCTION inline Real
Datum::JxW(const unsigned int qp)
{
  if (!isNodal())
    reinitTransform(qp);
  else
    _JxW = 1;

  return _JxW;
}

KOKKOS_FUNCTION inline Real3
Datum::q_point(const unsigned int qp)
{
  if (_displacement_variation && !_position_linearized)
    ::Kokkos::abort("A Kokkos object posed on the current configuration read the quadrature point "
                    "coordinates while its Jacobian with respect to the displacements was "
                    "evaluated. Define the precomputeQpPositionJacobian{Value,Grad}() hooks to "
                    "linearize the residual in the position.");

  if (_ad_displaced)
    ::Kokkos::abort("A pointwise AD Kokkos object posed on the current configuration read the "
                    "quadrature point coordinates as plain reals, which carry no derivatives with "
                    "respect to the displacements. Read them as dual numbers with adQPoint().");

  if (!isNodal())
    reinitTransform(qp);
  else
  {
    _xyz = _assembly.kokkosMesh().getNodePoint(_node);

    if (_displaced)
    {
      const auto & disp = _deformation.displacements();

      for (unsigned int c = 0; c < disp.components(); ++c)
      {
        auto & sys = _systems[disp.sys(c)];
        const auto u =
            sys.getVectorDofValue(sys.getNodeLocalDofIndex(_node, 0, disp.var(c)), disp.tag());

        // A runtime component index would place the point in local memory
        constexprIndex<3>(c, [&](auto i) { _xyz(i) += u; });
      }
    }
  }

  return _xyz;
}

KOKKOS_FUNCTION inline const Real3 &
Datum::current_q_point(const unsigned int qp)
{
  KOKKOS_ASSERT(!isNodal());

  reinitTransform(qp);

  return _xyz;
}

KOKKOS_FUNCTION inline const Real33 &
Datum::F_inv(const unsigned int qp)
{
  KOKKOS_ASSERT(!isNodal());

  reinitTransform(qp);

  return _F_inv;
}

KOKKOS_FUNCTION inline const Real3 &
Datum::grad_log_coord(const unsigned int qp)
{
  KOKKOS_ASSERT(!isNodal());

  reinitTransform(qp);

  return _grad_log_coord;
}

KOKKOS_FUNCTION inline const Real33 &
Datum::reference_dxi_dx(const unsigned int qp)
{
  KOKKOS_ASSERT(!isNodal());

  reinitTransform(qp);

  return _reference_dxi_dx;
}

KOKKOS_FUNCTION inline Real3
Datum::gradient(const unsigned int sys,
                const unsigned int var,
                const TagID tag,
                const unsigned int qp)
{
  KOKKOS_ASSERT(!isNodal());

  auto & system = _systems[sys];
  const auto fe = system.getFETypeID(var);
  const auto n_dofs = _assembly.getNumDofs(_elem.type, fe);

  Real3 grad = 0;

  for (unsigned int i = 0; i < n_dofs; ++i)
    grad += system.getVectorDofValue(system.getElemLocalDofIndex(_elem.id, i, var), tag) *
            (!isSide() ? _assembly.getGradPhi(_elem.subdomain, _elem.type, fe)(i, qp)
                       : _assembly.getGradPhiFace(_elem.subdomain, _elem.type, fe)(_side)(i, qp));

  return dxi_dx(qp) * grad;
}

KOKKOS_FUNCTION inline Real33
Datum::vectorGradient(const unsigned int sys,
                      const unsigned int var,
                      const TagID tag,
                      const unsigned int qp)
{
  KOKKOS_ASSERT(!isNodal());

  auto & system = _systems[sys];
  const auto fe = system.getFETypeID(var);
  const auto n_dofs = _assembly.getNumDofs(_elem.type, fe);

  Real33 grad = 0;

  for (unsigned int i = 0; i < n_dofs; ++i)
    grad +=
        system.getVectorDofValue(system.getElemLocalDofIndex(_elem.id, i, var), tag) *
        (!isSide() ? _assembly.getVectorGradPhi(_elem.subdomain, _elem.type, fe)(i, qp)
                   : _assembly.getVectorGradPhiFace(_elem.subdomain, _elem.type, fe)(_side)(i, qp));

  return grad * dxi_dx(qp).transpose();
}

KOKKOS_FUNCTION inline Real3
Datum::pushForward(const Real3 & grad_X, const unsigned int qp)
{
  return _displaced ? F_inv(qp).transpose() * grad_X : grad_X;
}

KOKKOS_FUNCTION inline Real33
Datum::pushForward(const Real33 & grad_X, const unsigned int qp)
{
  return _displaced ? grad_X * F_inv(qp) : grad_X;
}

KOKKOS_FUNCTION inline void
Datum::displacementVariation(const bool flag,
                             const bool normals_linearized,
                             const bool position_linearized)
{
  _displacement_variation = flag;
  _normals_linearized = normals_linearized;
  _position_linearized = position_linearized;
}

KOKKOS_FUNCTION inline Real3
Datum::normals(const unsigned int qp)
{
  KOKKOS_ASSERT(isSide());

  if (_displacement_variation && !_normals_linearized)
    ::Kokkos::abort("A Kokkos object posed on the current configuration read the normals while "
                    "its Jacobian with respect to the displacements was evaluated. Define the "
                    "precomputeQpNormalJacobian{Value,Grad}() hooks to linearize the residual in "
                    "the normal.");

  if (isSide())
    reinitTransform(qp);

  return _normal;
}

KOKKOS_FUNCTION inline void
Datum::resetTransform()
{
  _cached_qp = libMesh::invalid_uint;
  _dxi_dx = 0;
  _JxW = 0;
  _xyz = 0;
  _normal = 0;
  _F_inv = 0;
  _grad_log_coord = 0;
  _reference_dxi_dx = 0;
}

KOKKOS_FUNCTION inline void
Datum::reinitTransform(const unsigned int qp)
{
  if (_cached_qp == qp)
    return;

  if (!isSide())
  {
    _dxi_dx = _assembly.getDxiDx(_elem, qp);
    _JxW = _assembly.getJxW(_elem, qp);
    _xyz = _assembly.getQPoint(_elem, qp);
  }
  else
    _assembly.computePhysicalMap(_elem, _side, qp, &_dxi_dx, &_JxW, &_xyz, &_normal);

  _reference_dxi_dx = _dxi_dx;

  _F_inv.identity();
  _grad_log_coord = 0;

  if (_displaced)
  {
    // Compose the deformation gradient F = I + grad_X u, evaluated from the reference map, into
    // the map of the reference element to the current configuration
    const auto & disp = _deformation.displacements();
    const auto X = _xyz;

    Real33 F;
    F.identity();

    for (unsigned int c = 0; c < disp.components(); ++c)
    {
      auto & sys = _systems[disp.sys(c)];
      const auto var = disp.var(c);
      const auto tag = disp.tag();

      const auto grad_u = !isSide() ? sys.getVectorQpGrad(_elem, _qp_offset + qp, var, tag)
                                    : sys.getVectorQpGradFace(_elem, _side, _dxi_dx, qp, var, tag);
      const auto u = !isSide() ? sys.getVectorQpValue(_elem, _qp_offset + qp, var, tag)
                               : sys.getVectorQpValueFace(_elem, _side, qp, var, tag);

      // A runtime component index would place F and the point, with the datum that holds the
      // point, in local memory
      constexprIndex<3>(c,
                        [&](auto i)
                        {
                          for (unsigned int d = 0; d < 3; ++d)
                            F(i, d) += grad_u(d);

                          _xyz(i) += u;
                        });
    }

    _F_inv = F.inverse();

    const auto F_inv_T = _F_inv.transpose();
    const auto subdomain = _elem.subdomain;
    const auto coord = _assembly.coordTransformFactor(subdomain, _xyz);

    // The JxW of the reference map carries the coordinate transform factor at X
    Real ratio = F.determinant() * coord / _assembly.coordTransformFactor(subdomain, X);

    if (isSide())
    {
      const auto n = F_inv_T * _normal;
      const auto norm = n.norm();

      ratio *= norm;
      _normal = (1 / norm) * n;
    }

    _dxi_dx = F_inv_T * _dxi_dx;
    _JxW *= ratio;
    _grad_log_coord = (1 / coord) * _assembly.coordTransformFactorGradient(subdomain, _xyz);
  }

  _cached_qp = qp;
}

/**
 * Accessor of the outward unit normal vector of a side on the configuration of a Datum. The
 * framework owns the normals, and the base classes of side objects provide this accessor.
 */
class NormalAccessor
{
public:
  /**
   * Get the normal vector
   * @param datum The Datum object of the current thread
   * @param qp The local quadrature point index
   * @returns The normal vector
   */
  KOKKOS_FUNCTION Real3 operator()(Datum & datum, const unsigned int qp) const
  {
    return datum.normals(qp);
  }
};

/**
 * The Kokkos object that holds thread-private data in the parallel operations of Kokkos kernels
 */
class AssemblyDatum : public Datum
{
public:
  /**
   * Value and gradient that replace those of the trial function, so that a Jacobian hook evaluates
   * the derivative of its coefficient along a direction other than a shape function
   */
  struct TrialOverride
  {
    /// Replacement of the trial function value
    Real phi;
    /// Replacement of the trial function gradient on the configuration
    Real3 grad_phi;
    /// Replacement of the vector trial function value
    Real3 vector_phi;
    /// Replacement of the vector trial function gradient on the configuration, from which the
    /// replacement of its curl follows
    Real33 vector_grad_phi;
  };

  /**
   * Constructor for element and side data
   * @param elem The contiguous element ID of the current thread
   * @param side The side index of the current thread
   * @param assembly The Kokkos assembly
   * @param systems The Kokkos systems
   * @param ivar The Kokkos variable
   * @param jvar The coupled variable number
   * @param deformation The deformation that poses the geometry
   * @param comp The variable component
   */
  KOKKOS_FUNCTION
  AssemblyDatum(const ContiguousElementID elem,
                const unsigned int side,
                const Assembly & assembly,
                const Array<FESystem> & systems,
                const Variable & ivar,
                const unsigned int jvar,
                const Deformation & deformation,
                const unsigned int comp = 0)
    : AssemblyDatum(
          elem, side, assembly, systems, ivar, jvar, deformation, deformation.displaced(), comp)
  {
  }
  /**
   * Constructor for element and side data of a loop compiled for one configuration. The
   * instantiation on the reference configuration compiles out the composition of the deformation
   * gradient into the geometry.
   * @param elem The contiguous element ID of the current thread
   * @param side The side index of the current thread
   * @param assembly The Kokkos assembly
   * @param systems The Kokkos systems
   * @param ivar The Kokkos variable
   * @param jvar The coupled variable number
   * @param deformation The deformation that poses the geometry
   * @param comp The variable component
   * @tparam displaced Whether the configuration is the current configuration
   */
  template <bool displaced>
  KOKKOS_FUNCTION AssemblyDatum(const ContiguousElementID elem,
                                const unsigned int side,
                                const Assembly & assembly,
                                const Array<FESystem> & systems,
                                const Variable & ivar,
                                const unsigned int jvar,
                                const Deformation & deformation,
                                std::bool_constant<displaced>,
                                const unsigned int comp = 0)
    : AssemblyDatum(elem, side, assembly, systems, ivar, jvar, deformation, displaced, comp)
  {
    KOKKOS_ASSERT(displaced == deformation.displaced());
  }
  /**
   * Constructor for node data
   * @param elem The contiguous element ID of the current thread
   * @param assembly The Kokkos assembly
   * @param systems The Kokkos systems
   * @param ivar The Kokkos variable
   * @param jvar The coupled variable number
   * @param deformation The deformation that poses the geometry
   * @param comp The variable component
   */
  KOKKOS_FUNCTION
  AssemblyDatum(const ContiguousNodeID node,
                const Assembly & assembly,
                const Array<FESystem> & systems,
                const Variable & ivar,
                const unsigned int jvar,
                const Deformation & deformation,
                const unsigned int comp = 0)
    : AssemblyDatum(
          node, assembly, systems, ivar, jvar, deformation, deformation.displaced(), comp)
  {
  }
  /**
   * Constructor for node data of a loop compiled for one configuration. The instantiation on the
   * reference configuration compiles out the displacement of the node.
   * @param node The contiguous node ID of the current thread
   * @param assembly The Kokkos assembly
   * @param systems The Kokkos systems
   * @param ivar The Kokkos variable
   * @param jvar The coupled variable number
   * @param deformation The deformation that poses the geometry
   * @param comp The variable component
   * @tparam displaced Whether the configuration is the current configuration
   */
  template <bool displaced>
  KOKKOS_FUNCTION AssemblyDatum(const ContiguousNodeID node,
                                const Assembly & assembly,
                                const Array<FESystem> & systems,
                                const Variable & ivar,
                                const unsigned int jvar,
                                const Deformation & deformation,
                                std::bool_constant<displaced>,
                                const unsigned int comp = 0)
    : AssemblyDatum(node, assembly, systems, ivar, jvar, deformation, displaced, comp)
  {
    KOKKOS_ASSERT(displaced == deformation.displaced());
  }

  /**
   * Get the number of local DOFs
   * @returns The number of local DOFs
   */
  KOKKOS_FUNCTION unsigned int n_dofs() const { return _n_idofs; }
  /**
   * Get the number of local DOFs
   * @returns The number of local DOFs
   */
  KOKKOS_FUNCTION unsigned int n_idofs() const { return _n_idofs; }
  /**
   * Get the number of local DOFs for the coupled variable
   * @returns The number of local DOFs
   */
  KOKKOS_FUNCTION unsigned int n_jdofs() const { return _n_jdofs; }
  /**
   * Get the system number of variable
   * @returns The system number of variable
   */
  KOKKOS_FUNCTION unsigned int sys() const { return _sys; }
  /**
   * Get the variable number
   * @returns The variable number
   */
  KOKKOS_FUNCTION unsigned int var() const { return _ivar; }
  /**
   * Get the variable number
   * @returns The variable number
   */
  KOKKOS_FUNCTION unsigned int ivar() const { return _ivar; }
  /**
   * Get the coupled variable number
   * @returns The variable number
   */
  KOKKOS_FUNCTION unsigned int jvar() const { return _jvar; }
  /**
   * Get the variable FE type ID
   * @returns The variable FE type ID
   */
  KOKKOS_FUNCTION unsigned int fe() const { return _ife; }
  /**
   * Get the variable FE type ID
   * @returns The variable FE type ID
   */
  KOKKOS_FUNCTION unsigned int ife() const { return _ife; }
  /**
   * Get the coupled variable FE type ID
   * @returns The variable FE type ID
   */
  KOKKOS_FUNCTION unsigned int jfe() const { return _jfe; }
  /**
   * Get the variable component
   * @returns The variable component
   */
  KOKKOS_FUNCTION unsigned int comp() const { return _comp; }
  /**
   * Get the solution tag ID
   * @returns The solution tag ID
   */
  KOKKOS_FUNCTION TagID tag() const { return _tag; }
  /**
   * Set the replacement of the trial function
   * @param trial The replacement, or nullptr to restore the trial function
   */
  KOKKOS_FUNCTION void trialOverride(const TrialOverride * trial) { _trial_override = trial; }
  /**
   * Get the replacement of the trial function
   * @returns The replacement, or nullptr if the trial function is not replaced
   */
  KOKKOS_FUNCTION const TrialOverride * trialOverride() const { return _trial_override; }

protected:
  /**
   * Constructor for element and side data
   * @param elem The contiguous element ID of the current thread
   * @param side The side index of the current thread
   * @param assembly The Kokkos assembly
   * @param systems The Kokkos systems
   * @param ivar The Kokkos variable
   * @param jvar The coupled variable number
   * @param deformation The deformation that poses the geometry
   * @param displaced Whether the configuration is the current configuration
   * @param comp The variable component
   */
  KOKKOS_FUNCTION
  AssemblyDatum(const ContiguousElementID elem,
                const unsigned int side,
                const Assembly & assembly,
                const Array<FESystem> & systems,
                const Variable & ivar,
                const unsigned int jvar,
                const Deformation & deformation,
                const bool displaced,
                const unsigned int comp)
    : Datum(elem, side, assembly, systems, deformation, displaced),
      _tag(ivar.tag()),
      _sys(ivar.sys(comp)),
      _ivar(ivar.var(comp)),
      _jvar(jvar),
      _ife(systems[_sys].getFETypeID(_ivar)),
      _jfe(systems[_sys].getFETypeID(_jvar)),
      _n_idofs(assembly.getNumDofs(_elem.type, _ife)),
      _n_jdofs(systems[_sys].isScalarVariable(_jvar) ? systems[_sys].getNumScalarDofs(_jvar)
                                                     : assembly.getNumDofs(_elem.type, _jfe)),
      _comp(comp)
  {
  }
  /**
   * Constructor for node data
   * @param node The contiguous node ID of the current thread
   * @param assembly The Kokkos assembly
   * @param systems The Kokkos systems
   * @param ivar The Kokkos variable
   * @param jvar The coupled variable number
   * @param deformation The deformation that poses the geometry
   * @param displaced Whether the configuration is the current configuration
   * @param comp The variable component
   */
  KOKKOS_FUNCTION
  AssemblyDatum(const ContiguousNodeID node,
                const Assembly & assembly,
                const Array<FESystem> & systems,
                const Variable & ivar,
                const unsigned int jvar,
                const Deformation & deformation,
                const bool displaced,
                const unsigned int comp)
    : Datum(node, assembly, systems, deformation, displaced),
      _tag(ivar.tag()),
      _sys(ivar.sys(comp)),
      _ivar(ivar.var(comp)),
      _jvar(jvar),
      _ife(systems[ivar.sys(comp)].getFETypeID(_ivar)),
      _jfe(systems[ivar.sys(comp)].getFETypeID(_jvar)),
      _comp(comp)
  {
  }
  /**
   * Solution tag ID
   */
  const TagID _tag;
  /**
   * System number
   */
  const unsigned int _sys;
  /**
   * Variable numbers
   */
  const unsigned int _ivar, _jvar;
  /**
   * FE type IDs of variables
   */
  const unsigned int _ife, _jfe;
  /**
   * Number of local DOFs
   */
  const unsigned int _n_idofs = 1, _n_jdofs = 1;
  /**
   * Variable component
   */
  const unsigned int _comp;
  /**
   * Replacement of the trial function
   */
  const TrialOverride * _trial_override = nullptr;
};

} // namespace Moose::Kokkos

using Datum = Moose::Kokkos::Datum;
using AssemblyDatum = Moose::Kokkos::AssemblyDatum;
using FVDatum = Moose::Kokkos::FVDatum;
