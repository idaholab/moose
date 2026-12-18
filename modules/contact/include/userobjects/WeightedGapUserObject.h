//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "MortarUserObject.h"
#include "MortarContactPressureProvider.h"

/**
 * Creates dof object to weighted gap map
 */
class WeightedGapUserObject : public MortarUserObject, public MortarContactPressureProvider
{
public:
  static InputParameters validParams();

  /**
   * Request the secondary face point-neighbor matrix coupling that nodal-normal derivatives need.
   * MortarConsumerInterface supplies the geometric and algebraic relationship manager; this adds
   * the coupling relationship manager, which is attached through a separate system lifecycle.
   */
  static void addNodalNormalCoupling(InputParameters & params);

  WeightedGapUserObject(const InputParameters & parameters);

  virtual void initialize() override;
  virtual void execute() override;
  virtual void finalize() override;
  virtual void initialSetup() override;

  /**
   * Get the degree of freedom to weighted gap information
   */
  const std::unordered_map<const DofObject *, std::pair<ADReal, Real>> & dofToWeightedGap() const;

  /**
   * @param dof Node/element dof object
   * @param normalization The normalization stored with the dof in \p dofToWeightedGap()
   * @return The normalization with its dependence on the mortar segment geometry when it was
   * computed with segment geometry derivatives, otherwise \p normalization
   */
  ADReal adNormalization(const DofObject * dof, Real normalization) const;

  /**
   * @return The contact force at quadrature points on the mortar segment
   */
  virtual const ADVariableValue & contactPressure() const = 0;

  /**
   * @param node Secondary node of the current secondary lower-dimensional element
   * @return The nodal normal contact pressure at that node, carrying its derivatives
   *
   * Consumers interpolate each nodal pressure with that node's normal to build the contact traction
   * vector \f$\sum_j \Phi_j z_{n,j} \mathbf{n}_j\f$. This nodal traction interpolation is the
   * discrete transpose of the weighted gap and balances the two sides of the interface; see
   * Popp et al., Comput Methods Appl Mech Eng 264 (2013) 67, Eq. (11).
   * The default reports that this operation is not available.
   */
  virtual ADReal nodalContactPressure(const Node & node) const override;

  /**
   * @return The basis that interpolates the contact traction. Under the Petrov-Galerkin approach,
   * this is the dual basis; \p test() is the auxiliary standard basis used by the weighted gap.
   * The default returns \p test().
   */
  virtual const VariableTestValue & tractionBasis() const override;

  /**
   * @return The finite element type of \p tractionBasis(). The default returns \p testFEType().
   */
  virtual const libMesh::FEType & tractionBasisFEType() const { return testFEType(); }

  /// @return Whether \p tractionBasis() uses dual shape functions
  virtual bool tractionBasisUsesDual() const { return false; }

  /**
   * @return The finite element type of \p test(), which selects its AD values when
   * segment_geometry_derivatives = true
   */
  virtual const libMesh::FEType & testFEType() const;

  /// @return Whether \p test() uses dual shape functions
  virtual bool testUsesDual() const { return false; }

  /// Whether AD includes the displacement dependence of the mortar segment geometry
  bool segmentGeometryDerivatives() const { return _segment_geometry_derivatives; }

  /**
   * @param node Node pointer
   * @return The normal contact pressure at the node
   */
  virtual Real getNormalContactPressure(const Node * const /*node*/) const = 0;

  /**
   * @param node Node pointer
   * @return The normal gap at the node
   */
  virtual Real getNormalGap(const Node * const /*node*/) const;

  /// Whether this formulation includes displacement derivatives of the secondary nodal normals
  virtual bool usesNodalNormalDerivatives() const = 0;

  /// Whether the current assembly records nodal-normal derivatives for this object's system
  bool shouldRecordNodalNormalDerivatives() const;

  /// @param component The displacement component index (0=x, 1=y, 2=z)
  /// @return This object's displacement variable for that component, or nullptr if the problem is
  /// not three-dimensional and \p component is 2
  const MooseVariable * dispVar(unsigned int component) const;

  /**
   * Return the cached contact normal for the supplied lower-dimensional secondary element node.
   * The raw value is the stored normalized secondary nodal normal. Coordinate derivatives are
   * included while this object's formulation and the current assembly mode require them.
   */
  const ADRealVectorValue & contactNormal(const Elem & lower_secondary_elem,
                                          unsigned int nodal_index) const;

  /**
   * Contact normal for the supplied lower-dimensional secondary element node: contactNormal()
   * with \p is_ad while nodal-normal derivatives are recorded, the stored nodal normal otherwise.
   * It returns a copy, so quadrature-point loops that only run while derivatives are recorded
   * should call contactNormal() instead.
   */
  template <bool is_ad>
  GenericRealVectorValue<is_ad> genericContactNormal(const Elem & lower_secondary_elem,
                                                     unsigned int nodal_index) const;

  /**
   * Compute physical gap from integration gap quantity
   */
  Real physicalGap(const std::pair<ADReal, Real> & gap) const
  {
    return MetaPhysicL::raw_value(gap.first) / gap.second;
  }

  /**
   * Node-based Lagrange-multiplier scaling factor kappa_j of Popp et al. (2013), implemented by
   * LMWeightedGapUserObject. The unit default recovers the unscaled formulation.
   */
  virtual Real nodalScale(const DofObject * const /*dof*/) const { return 1; }

  /**
   * @return \p nodalScale() with its dependence on the mortar segment geometry when it was
   * computed with segment geometry derivatives
   */
  virtual ADReal adNodalScale(const DofObject * const dof) const { return nodalScale(dof); }

  /// @return Whether node-based Lagrange-multiplier scaling is active
  virtual bool usesNodalScaling() const { return false; }

  /**
   * @param dof Node/element dof object
   * @param covered_normalization The covered-region normalization for this dof (the second entry
   * of dofToWeightedGap()'s value)
   * @return The divisor to use for `normalize_c`. Defaults to the covered-region normalization
   * passed in, so `normalize_c` alone is unaffected; overridden by LMWeightedGapUserObject to
   * return a coverage-independent (full-element) integral instead when node-based scaling is
   * active, so the two mechanisms do not double-count coverage.
   */
  virtual Real normalizeCDivisor(const DofObject * const /*dof*/,
                                 const Real covered_normalization) const
  {
    return covered_normalization;
  }

  /**
   * @param dof Node/element dof object
   * @param covered_normalization The covered-region normalization stored with the dof in
   * \p dofToWeightedGap()
   * @return \p normalizeCDivisor() with its dependence on the mortar segment geometry when it was
   * computed with segment geometry derivatives
   */
  virtual ADReal adNormalizeCDivisor(const DofObject * const dof,
                                     const Real covered_normalization) const
  {
    return adNormalization(dof, covered_normalization);
  }

  /**
   * @param node Node pointer
   * @param component Component of the frictional pressure vector
   * @return The frictional contact pressure at the node
   */
  virtual Real getFrictionalContactPressure(const Node * const /*node*/,
                                            const unsigned int /*component*/) const
  {
    mooseError("Not available in base class.");
  }

  /**
   * @param node Node pointer
   * @param component Component of the local slip vector
   * @return The accumulated slip at the node
   */
  virtual Real getAccumulatedSlip(const Node * const /*node*/,
                                  const unsigned int /*component*/) const
  {
    mooseError("Not available in base class.");
  }

  /**
   * @param node Node pointer
   * @param component Component of the local slip vector
   * @return The tangential velocity at the node with local components
   */
  virtual Real getTangentialVelocity(const Node * const /*node*/,
                                     const unsigned int /*component*/) const
  {
    mooseError("Not available in base class.");
  }

protected:
  /**
   * Computes properties that are functions only of the current quadrature point (\p _qp), e.g.
   * indepedent of shape functions
   */
  virtual void computeQpProperties();

  /**
   * Computes properties that are functions both of \p _qp and \p _i, for example the weighted gap
   */
  virtual void computeQpIProperties();

  /**
   * @return The test function associated with the weighted gap
   */
  virtual const VariableTestValue & test() const = 0;

  /**
   * @return Whether the gap constraint will be enforced solely by the owner of the weighted gap or
   * will be enforced in a distributed way (like in a penalty method)
   */
  virtual bool constrainedByOwner() const = 0;

  /**
   * Find a value in a map or return a default if the key doesn't exist
   */
  template <typename K, typename V>
  V
  findValue(const std::unordered_map<K, V> & map, const K & key, const V & default_value = 0) const
  {
    const auto it = map.find(key);
    if (it == map.end())
      return default_value;
    return it->second;
  }

  /**
   * Add displacement derivatives to the current coordinate of the node with local index
   * \p node_index on \p face.
   */
  ADPoint nodalCoordinate(const Elem & face, unsigned int node_index) const;

  /// The base finite element problem
  FEProblemBase & _fe_problem;

  /// The value of the gap at the current quadrature point
  ADReal _qp_gap;

  /// The value of the LM at the current quadrature point
  Real _qp_factor;

  /// Whether the dof objects are nodal; if they're not, then they're elemental
  const bool _nodal;

  /// The x displacement variable
  const MooseVariable * const _disp_x_var;
  /// The y displacement variable
  const MooseVariable * const _disp_y_var;
  /// For 2D mortar contact no displacement will be specified, so const pointers used
  const bool _has_disp_z;
  /// The z displacement variable
  const MooseVariable * const _disp_z_var;

  /// x-displacement on the secondary face
  const ADVariableValue & _secondary_disp_x;
  /// x-displacement on the primary face
  const ADVariableValue & _primary_disp_x;
  /// y-displacement on the secondary face
  const ADVariableValue & _secondary_disp_y;
  /// y-displacement on the primary face
  const ADVariableValue & _primary_disp_y;
  /// z-displacement on the secondary face
  const ADVariableValue * const _secondary_disp_z;
  /// z-displacement on the primary face
  const ADVariableValue * const _primary_disp_z;

  /// Member for handling change of coordinate systems (xyz, rz, spherical)
  const MooseArray<Real> & _coord;

  /// Vector for computation of weighted gap with nodal normals
  ADRealVectorValue _qp_gap_nodal;

  /// Vector for computation of relative displacement (determines mixity ratio in interface problems)
  ADRealVectorValue _qp_displacement_nodal;

  /// A map from node to weighted gap and normalization (if requested)
  std::unordered_map<const DofObject *, std::pair<ADReal, Real>> _dof_to_weighted_gap;

  /// A map from node to weighted displacements
  std::unordered_map<const DofObject *, ADRealVectorValue> _dof_to_weighted_displacements;

  /// A pointer members that can be used to help avoid copying ADReals
  const ADReal * _weighted_gap_ptr = nullptr;
  const Real * _normalization_ptr = nullptr;

  /// A pointer to the test function associated with the weighted gap. We have this member so that
  /// we don't do virtual calls during inner quadrature-point/test-function loops
  const VariableTestValue * _test = nullptr;

  /// The AD values of \p test() that carry the motion of the mortar segment quadrature points.
  /// Only set when segment_geometry_derivatives = true and only filled when
  /// \p _ad_segment_geometry is true.
  const MooseArray<std::vector<ADReal>> * _ad_test = nullptr;

  /// The AD mortar segment JxW and coord at the current quadrature point. Only set when
  /// \p _ad_segment_geometry is true.
  ADReal _ad_qp_factor;

  /// A map from node to the normalization in \p _dof_to_weighted_gap including its derivatives.
  /// Only filled when \p _ad_segment_geometry is true.
  std::unordered_map<const DofObject *, ADReal> _dof_to_ad_normalization;

  /// AD nodal normals, each averaged over the secondary faces containing that node
  mutable std::unordered_map<const Node *, ADRealVectorValue> _ad_nodal_normals;

  /// Whether the weighted gap is associated with nodes or elements (like for a CONSTANT MONOMIAL
  /// Lagrange multiplier). We have this member so that we don't do virtual calls during inner
  /// quadrature-point/test-function loops
  bool _is_weighted_gap_nodal = true;

  /// Quadrature point index for the mortar segments
  unsigned int _qp = 0;

  /// Test function index
  unsigned int _i = 0;
};

inline const std::unordered_map<const DofObject *, std::pair<ADReal, Real>> &
WeightedGapUserObject::dofToWeightedGap() const
{
  return _dof_to_weighted_gap;
}
