//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "LinearFVFluxKernel.h"
#include "RhieChowMassFlux.h"
#include "LinearFVAdvectionDiffusionBC.h"
#include "FVAdvectedInterpolationMethod.h"
#include "FVInterpolationMethodInterface.h"

class LinearFVGradientReader;

/**
 * An advection kernel that implements the advection term for the passive scalar transport equation.
 */
class LinearFVScalarAdvection : public LinearFVFluxKernel, public FVInterpolationMethodInterface
{
public:
  static InputParameters validParams();
  LinearFVScalarAdvection(const InputParameters & params);

  virtual Real computeElemMatrixContribution() override;

  virtual Real computeNeighborMatrixContribution() override;

  virtual Real computeElemRightHandSideContribution() override;

  virtual Real computeNeighborRightHandSideContribution() override;

  virtual Real computeBoundaryMatrixContribution(const LinearFVBoundaryCondition & bc) override;

  virtual Real computeBoundaryRHSContribution(const LinearFVBoundaryCondition & bc) override;

  virtual void setupFaceData(const FaceInfo * face_info) override;

protected:
  /// The flux carried across the current boundary face by the advected quantity, oriented outward
  /// from the active cell
  virtual Real boundaryFaceFlux() const { return _volumetric_face_flux; }

  /// The Rhie-Chow user object that provides us with the face velocity
  const RhieChowMassFlux & _mass_flux_provider;

  /// Container for the velocity on the face which will be reused in the advection term's
  /// matrix and right hand side contribution
  Real _volumetric_face_flux;

  /// Optional density multiplying the advective flux, so that the conservative form
  /// div(rho phi u) is assembled rather than div(phi u). Null when absent. The matching 'factor'
  /// must be set on the time derivative kernel for the pair to be consistent.
  const Moose::Functor<Real> * const _density;

  /// The density on the current face, set in setupFaceData when a density was supplied
  Real _face_density;

private:
  /// The interpolation method to use for the advected quantity
  const FVAdvectedInterpolationMethod & _adv_interp_method;

  /// Gradient field used by advected interpolations that require gradients.
  const LinearFVGradientReader * const _gradient_field;

  /// Cached weights/correction for the current face (refreshed in setupFaceData)
  FVAdvectedInterpolationMethod::AdvectedSystemContribution _adv_interp_result;

  /// Reusable gradient storage used when advected interpolation requires gradients.
  VectorValue<Real> _elem_grad_storage;
  VectorValue<Real> _neighbor_grad_storage;
};
