//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "FVFluxKernel.h"
#include "SWEFluxUtils.h"

/**
 * Face fluxes of the shallow water equations. The kernel acts on the water depth variable and
 * also assembles the momentum equations, so that the Riemann problem of a face is solved once
 * and each side can receive its own well-balancing pressure term. On a surface mesh embedded in
 * three dimensions the momentum is a Cartesian vector with three components.
 */
class SWEFVFluxKernel : public FVFluxKernel
{
public:
  static InputParameters validParams();
  SWEFVFluxKernel(const InputParameters & params);

  // keep the overloads without a face visible next to the ones overridden here
  using FVFluxKernel::computeResidual;
  void computeResidual(const FaceInfo & fi) override;
  using FVFluxKernel::computeJacobian;
  void computeJacobian(const FaceInfo & fi) override;
  using FVFluxKernel::computeResidualAndJacobian;
  void computeResidualAndJacobian(const FaceInfo & fi) override;

protected:
  ADReal computeQpResidual() override final;

  /// What to add to the global system
  enum class Assemble
  {
    RESIDUAL,
    JACOBIAN,
    BOTH
  };

  /// Compute the face contributions to all equations on both sides and add them
  void assemble(const FaceInfo & fi, Assemble what);

  /// Conserved variables and bed elevation of the given face side
  SWE::State<ADReal> faceState(const Moose::FaceArg & face, const Moose::StateArg & time) const;

  /// Conserved variables and bed elevation of a cell
  SWE::State<ADReal> elemState(const Moose::ElemArg & elem, const Moose::StateArg & time) const;

  /// Whether the cell or one of its face neighbors is dry
  bool nearDry(const Elem & elem, const Moose::StateArg & time) const;

  /// Conserved variables h, hu, hv
  const Moose::Functor<ADReal> & _h;
  const Moose::Functor<ADReal> & _hu;
  const Moose::Functor<ADReal> & _hv;
  /// z-momentum, or nullptr on planar meshes
  const Moose::Functor<ADReal> * const _hw;
  /// Bed elevation
  const Moose::Functor<ADReal> & _b;
  /// Gravitational acceleration
  const Moose::Functor<ADReal> & _g;

  /// The variables whose equations are assembled, in the order h, hu, hv and, if present, hw
  std::vector<const MooseVariableFieldBase *> _vars;

  const SWE::FluxType _flux_type;
  /// Limiter of the linear reconstruction of the face states
  const Moose::FV::LimiterType _limiter_type;
  const Real _dry_depth;
};
