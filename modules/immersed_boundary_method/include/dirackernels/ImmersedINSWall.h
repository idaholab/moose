//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ImmersedSurfaceKernelBase.h"

/** Additional impermeable wall terms for INSMass and the component Laplacian momentum form. */
class ImmersedINSWall : public ImmersedSurfaceKernelBase
{
public:
  static InputParameters validParams();
  ImmersedINSWall(const InputParameters & parameters);

  void initialSetup() override;

protected:
  ADReal computeQpResidual() override;
  /// Error if an ImmersedNitscheBC on the same velocity and surface uses another formulation.
  void checkFormulation() const;
  /// Error unless the momentum operator and the pressure traction partner match these wall terms.
  void checkWallPartners() const;

  /// Whether this is the pressure adjoint term of the mass equation (else the momentum penalty)
  const bool _mass_row;
  /// Velocity component of this term
  const unsigned int _component;
  /// Velocity component value
  const ADVariableValue & _velocity;
  /// Prescribed wall velocity component
  const Moose::Functor<ADReal> & _wall_value;
  /// Fluid density of the transient penalty
  const Real _density;
  /// Coefficient of the transient penalty rho h / dt
  const Real _temporal_penalty;
  /// +1 for the symmetric adjoint pressure term, -1 for the nonsymmetric one.
  const Real _adjoint_sign;
  /// Jump in the volume weight across the interface.
  Real _flux_jump = 1;
  /// Coefficient of the test function at the current point
  ADReal _residual_factor;
};
