//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ADMortarConstraint.h"
#include "MortarNodalFrames.h"

#include <unordered_map>

/**
 * Computes the weighted gap that will later be used to enforce the
 * zero-penetration mechanical contact conditions
 */
class ComputeWeightedGapCartesianLMMechanicalContact : public ADMortarConstraint
{
public:
  static InputParameters validParams();

  ComputeWeightedGapCartesianLMMechanicalContact(const InputParameters & parameters);
  using ADMortarConstraint::computeResidual;
  void computeResidual(Moose::MortarType mortar_type) override;
  using ADMortarConstraint::computeJacobian;
  void computeJacobian(Moose::MortarType mortar_type) override;
  void initialSetup() override;
  void residualSetup() override;
  void jacobianSetup() override final;
  void post() override;

  /**
   * Copy of the post routine but that skips assembling inactive nodes
   */
  void
  incorrectEdgeDroppingPost(const std::unordered_set<const Node *> & inactive_lm_nodes) override;

protected:
  ADReal computeQpResidual(Moose::MortarType mortar_type) final;

  /**
   * Computes properties that are functions only of the current quadrature point (\p _qp), e.g.
   * indepedent of shape functions
   */
  virtual void computeQpProperties();

  /**
   * Computes properties that are functions both of \p _qp and \p _i, for example the weighted gap
   */
  virtual void computeQpIProperties();

  void timestepSetup() override;
  /**
   * Method called from \p post(). Used to enforce node-associated constraints. E.g. for the base \p
   * ComputeWeightedGapLMMechanicalContact we enforce the zero-penetration constraint in this method
   * using an NCP function. This is also where we actually feed the node-based constraint
   * information into the system residual and Jacobian
   */
  virtual void enforceConstraintOnDof(const DofObject * const dof);

  /// x-displacement on the secondary face
  const ADVariableValue & _secondary_disp_x;
  /// x-displacement on the primary face
  const ADVariableValue & _primary_disp_x;
  /// y-displacement on the secondary face
  const ADVariableValue & _secondary_disp_y;
  /// y-displacement on the primary face
  const ADVariableValue & _primary_disp_y;

  /// For 2D mortar contact no displacement will be specified, so const pointers used
  const bool _has_disp_z;
  /// z-displacement on the secondary face
  const ADVariableValue * const _secondary_disp_z;
  /// z-displacement on the primary face
  const ADVariableValue * const _primary_disp_z;

  /// This factor multiplies the weighted gap. This member, provided through a user parameter,
  /// should be of a value such that its product with the gap is on the same scale as the lagrange
  /// multiplier
  const Real _c;

  /// The value of the gap at the current quadrature point
  ADReal _qp_gap;

  /// The value of the LM at the current quadrature point
  Real _qp_factor;

  /// Whether to normalize weighted gap by weighting function norm
  bool _normalize_c;

  /// Whether the dof objects are nodal; if they're not, then they're elemental
  const bool _nodal;

  /// Cartesian Lagrange multipliers for mechanical contact
  std::vector<MooseVariable *> _lm_vars;

  /// The x displacement variable
  const MooseVariable * const _disp_x_var;
  /// The y displacement variable
  const MooseVariable * const _disp_y_var;
  /// The z displacement variable
  const MooseVariable * const _disp_z_var;

  /// Vector for computation of weighted gap with nodal normals
  ADRealVectorValue _qp_gap_nodal;

  /// A map from node to weighted gap and normalization (if requested)
  std::unordered_map<const DofObject *, std::pair<ADReal, Real>> _dof_to_weighted_gap;

  /// A map from LM degree of freedom to the secondary node whose frame projects its multipliers,
  /// and that node's stored normal. Filled from the local mortar segments, and in post() for
  /// locally owned nodes whose weighted gap comes only from other processes (dofFrameNode())
  std::unordered_map<const DofObject *, std::pair<const Node *, Point>> _dof_to_frame_node;

  /// A map from node to normal vector (2D) - old
  std::unordered_map<const DofObject *, RealVectorValue> _dof_to_old_normal_vector;

  /// Secondary nodal normals and tangents with their displacement derivatives
  Moose::Mortar::ADNodalFrames _nodal_frames;

  /// @return The secondary node of \p dof and its stored normal, added to _dof_to_frame_node from
  /// the mortar generation object when no local mortar segment contains \p dof
  const std::pair<const Node *, Point> & dofFrameNode(const DofObject * dof);

  /// @return The normal of the frame projecting the multipliers of \p dof
  const ADRealVectorValue & dofNormal(const DofObject * dof);

  /// @return The tangents of the frame projecting the multipliers of \p dof
  const std::array<ADRealVectorValue, 2> & dofTangents(const DofObject * dof);

  /// A pointer members that can be used to help avoid copying ADReals
  const ADReal * _weighted_gap_ptr = nullptr;
  const Real * _normalization_ptr = nullptr;
};
