//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "LagrangianStressDivergenceBase.h"
#include "GradientOperator.h"
#include "Assembly.h"

/// Enforce equilibrium with an updated Lagrangian formulation
///
/// This class enforces equilibrium when  used in conjunction with
/// the corresponding strain calculator (CalculateStrainLagrangianKernel)
/// and with either a stress calculator that provides the
/// Cauchy stress ("stress") and the appropriate "cauchy_jacobian",
/// which needs to be the derivative of the increment in Cauchy stress
/// with respect to the increment in the spatial velocity gradient.
///
/// This kernel should be used with the new "ComputeLagrangianStressBase"
/// stress update system and the "ComputeLagrangianStrain" system for strains.
///
/// use_displaced_mesh must be true for large deformation kinematics
/// The kernel enforces this with an error
///
template <class G>
class UpdatedLagrangianStressDivergenceBase : public LagrangianStressDivergenceBase, public G
{
public:
  static InputParameters baseParams()
  {
    InputParameters params = LagrangianStressDivergenceBase::validParams();
    return params;
  }
  static InputParameters validParams();
  UpdatedLagrangianStressDivergenceBase(const InputParameters & parameters);
  virtual void initialSetup() override;

protected:
  virtual RankTwoTensor gradTest(unsigned int component) override;
  virtual RankTwoTensor gradTrial(unsigned int component) override;
  virtual void jacobianSetup() override;
  virtual void precalculateJacobian() override;
  virtual void precalculateOffDiagJacobian(unsigned int jvar) override;
  virtual void precalculateJacobianDisplacement(unsigned int component) override;
  virtual Real computeQpResidual() override;
  virtual Real computeQpJacobianDisplacement(unsigned int alpha, unsigned int beta) override;
  virtual Real computeQpJacobianTemperature(unsigned int cvar) override;
  virtual Real computeQpJacobianOutOfPlaneStrain() override { return 0; }

  /// The Cauchy stress
  const MaterialProperty<RankTwoTensor> & _stress;

  // The derivative of the increment in Cauchy stress w.r.t. the increment in the spatial velocity
  // gradient
  const MaterialProperty<RankFourTensor> & _material_jacobian;

  // @{
  // The assembly quantities in the reference frame for stabilization
  Assembly & _assembly_undisplaced;
  const VariablePhiGradient & _grad_phi_undisplaced;
  const MooseArray<Real> & _JxW_undisplaced;
  const MooseArray<Real> & _coord_undisplaced;
  const MooseArray<Point> & _q_point_undisplaced;
  // @}

private:
  /// The unstabilized trial function gradient. F-bar stabilization is handled explicitly in
  /// computeQpJacobianDisplacement via the strain-calculator F-bar partials, so the UL kernel
  /// does not need a separate gradTrialStabilized helper.
  virtual RankTwoTensor gradTrialUnstabilized(unsigned int component);

  /**
   * @brief Build the per-element factors of the material Jacobian for trial component beta.
   *
   * The material term is grad_test : (C D S A) : delta_grad_u, in which every rank-four factor is
   * a quadrature point property and so is constant over the (_i, _j) shape function pairs that
   * Kernel::computeJacobian iterates. Because _qp is the innermost of those loops there is no
   * enclosing per-quadrature-point scope to hoist the chain into, so it is composed here, once
   * per element, and contracted against the test gradient to leave a rank-two factor per
   * (_i, _qp) and per (_j, _qp). computeQpJacobianDisplacement is then a double contraction
   * instead of six rank-four by rank-two products.
   */
  void precalculateJacobianCaches(unsigned int beta);

  /**
   * @brief Build the test side factors, which depend only on the element.
   *
   * Split out of precalculateJacobianCaches because neither the rank-four chain nor the test
   * gradients depend on the trial component, so they survive across the per-beta calls that
   * precede the displacement blocks of a single element.
   */
  void precalculateJacobianTestFactors();

  /// @{
  /// Per-element material Jacobian factors, indexed [_i][_qp] on the test side and [_j][_qp] on
  /// the trial side. The `_avg` pair carries the non-local F-bar contribution and is populated
  /// only when _stabilize_strain. See precalculateJacobianCaches.
  std::vector<std::vector<RankTwoTensor>> _jac_test_local;
  std::vector<std::vector<RankTwoTensor>> _jac_test_avg;
  std::vector<std::vector<RankTwoTensor>> _jac_trial_local;
  std::vector<std::vector<RankTwoTensor>> _jac_trial_avg;
  /// @}

  /// Element the test side factors were built for, reset by jacobianSetup because element
  /// pointers are only unique within one Jacobian evaluation
  const libMesh::Elem * _jac_cache_elem = nullptr;
};

template <>
inline InputParameters
UpdatedLagrangianStressDivergenceBase<GradientOperatorCartesian>::validParams()
{
  InputParameters params = UpdatedLagrangianStressDivergenceBase::baseParams();
  params.addClassDescription(
      "Enforce equilibrium with an updated Lagrangian formulation in Cartesian coordinates.");
  return params;
}

template <>
inline void
UpdatedLagrangianStressDivergenceBase<GradientOperatorCartesian>::initialSetup()
{
  // Derives _large_kinematics from the strain calculator's LARGE_KINEMATICS guarantee.
  LagrangianStressDivergenceBase::initialSetup();

  if (getBlockCoordSystem() != Moose::COORD_XYZ)
    mooseError("This kernel should only act in Cartesian coordinates.");

  // The updated Lagrangian kernel integrates on the displaced mesh iff large kinematics is on;
  // large_kinematics is derived from the strain calculator, so validate the pairing here.
  if (_large_kinematics && !getParam<bool>("use_displaced_mesh"))
    mooseError("The UpdatedLagrangianStressDivergence kernels require use_displaced_mesh = true "
               "for large_kinematics = true");
  if (!_large_kinematics && getParam<bool>("use_displaced_mesh"))
    mooseError("The UpdatedLagrangianStressDivergence kernels require use_displaced_mesh = false "
               "for large_kinematics = false");
}

typedef UpdatedLagrangianStressDivergenceBase<GradientOperatorCartesian>
    UpdatedLagrangianStressDivergence;
