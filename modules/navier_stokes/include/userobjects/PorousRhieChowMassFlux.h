//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "RhieChowMassFlux.h"
#include "FaceCenteredMapFunctor.h"
#include <unordered_set>

class PressureJumpModel;
namespace NS::FV
{
struct PressureJumpInterfaceData;
}

/**
 * Computes Rhie-Chow face mass fluxes for porous flow with optional internal pressure jumps.
 *
 * This object supplies side-specific porosity values to porous momentum kernels, maintains the
 * relaxed pressure jump on each modeled baffle face, and applies the jump consistently to pressure
 * reconstruction and face fluxes.
 */
class PorousRhieChowMassFlux : public RhieChowMassFlux
{
public:
  static InputParameters validParams();

  /**
   * Construct the porous Rhie-Chow mass flux object.
   * @param params The input parameters for the object
   */
  PorousRhieChowMassFlux(const InputParameters & params);

  void
  linkMomentumPressureSystems(const std::vector<LinearSystem *> & momentum_systems,
                              LinearSystem & pressure_system,
                              const std::vector<unsigned int> & momentum_system_numbers) override;

  void computeHbyA(bool verbose) override;

  /**
   * Return the porosity on one side of a face.
   * @param fi The face on which to evaluate porosity
   * @param elem_side Whether to use the element side instead of the neighbor side
   * @param time The solution state at which to evaluate porosity
   */
  Real getFaceSidePorosity(const FaceInfo & fi, bool elem_side, const Moose::StateArg & time) const;

  /**
   * Return the pressure jump seen from one side of a baffle face.
   * @param fi The face on which to query the jump
   * @param elem_side Whether to return the jump seen from the element side
   */
  Real getSignedBaffleJump(const FaceInfo & fi, bool elem_side) const;

  /// Whether a face is governed by a pressure-jump model.
  bool faceIsBaffle(const FaceInfo & fi) const;

  /// Whether at least one pressure-jump model is configured.
  bool hasPressureBaffles() const { return !_pressure_jump_models.empty(); }

  /**
   * Return the superficial velocity at a baffle face as seen from one side.
   *
   * The velocity is extrapolated from the side's cell center with that side's velocity gradient,
   * which is exact for a velocity that is linear on each side and needs no data from across the
   * baffle. Before linkMomentumPressureSystems() collects the FVVelocityJumpGreenGaussGradient
   * velocity gradients, no gradient is available and the cell velocity is returned.
   * @param fi The baffle face
   * @param elem_side Whether to return the element-side state
   */
  RealVectorValue baffleFaceVelocity(const FaceInfo & fi, bool elem_side) const;

  /**
   * Return the normal superficial velocity at a baffle face, recovered from the shared face mass
   * flux and the face-interpolated density. Density is assumed to vary smoothly across the
   * baffle, so both sides share this value.
   * @param fi The baffle face
   */
  Real baffleNormalVelocity(const FaceInfo & fi) const;

  /// Cell coefficient whose face interpolation forms the pressure-diffusion tensor.
  Real cellPressureDiffusionCoefficient(const ElemInfo & elem_info, unsigned int component) const;

  /// Whether the pressure-diffusion kernel and cell coefficients are ready for interface use.
  bool pressureDiffusionDataReady() const;

  /// Whether the linked pressure-diffusion kernel applies a nonorthogonal correction.
  bool pressureDiffusionUsesNonorthogonalCorrection() const;

  /**
   * Construct the complete pressure-jump operator for a face.
   * @param fi The face on which to construct the operator
   * @param elem_gradient The lagged pressure gradient in the element
   * @param neighbor_gradient The lagged pressure gradient in the neighbor
   * @param face_area The area multiplier used by the caller's flux convention
   */
  NS::FV::PressureJumpInterfaceData
  pressureJumpInterfaceData(const FaceInfo & fi,
                            const RealVectorValue & elem_gradient,
                            const RealVectorValue & neighbor_gradient,
                            Real face_area) const;

  /// Populate baffle-jump storage after initializing the pressure coupling field.
  void initCouplingField() override;

  /// Clear face-indexed baffle-jump data after a mesh change.
  void meshChanged() override;

  /// Save the baffle jumps at the start of a time step, or restore them when a rejected step is
  /// repeated, before the base class rebuilds the face fields that depend on them.
  void timestepSetup() override;

private:
  /// Populate the face H/A and 1/A fields, with the H/A flux on baffle faces from the one-sided
  /// momentum relations.
  void populateCouplingFunctors(const std::vector<NumericVector<Number> *> & raw_hbya,
                                const std::vector<NumericVector<Number> *> & raw_Ainv) override;

  /// Overwrite the cached cell fluid volumes with cell volume times porosity.
  void setupPorousMeshInformation();

  /// Recompute and relax the pressure jumps using the current face mass fluxes.
  void updateBaffleJumps();

  /// Return the pressure-jump model that applies to the face, or null if there is none.
  const PressureJumpModel * getPressureJumpModel(const FaceInfo & fi) const;

  /// Porosity functor.
  const Moose::Functor<Real> & _eps;

  /// Pressure-jump models with mutually disjoint boundary sets.
  std::vector<const PressureJumpModel *> _pressure_jump_models;

  /// Under-relaxation factor applied when updating pressure jumps.
  const Real _pressure_jump_relaxation;

  /// Published velocity gradients, one per component, read by the baffle face states.
  std::vector<const LinearFVGradientReader *> _velocity_gradients;

  /// Restartable face field storing pressure as non-owner minus owner.
  FaceCenteredMapFunctor<Real, std::unordered_map<dof_id_type, Real>> & _baffle_jump;

  /// Baffle jumps at the start of the current time step, restored when the step is rejected and
  /// repeated. Only baffle faces are stored.
  std::unordered_map<dof_id_type, Real> _accepted_baffle_jump;
};
