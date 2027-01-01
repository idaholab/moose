//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "FVFluxBC.h"
#include "SWEFluxUtils.h"

/**
 * Base class of shallow water boundary conditions that are imposed through a ghost state. The
 * boundary flux is the numerical flux between the state of the boundary cell and the ghost state
 * that a derived class provides. Like SWEFVFluxKernel, the boundary condition acts on the water
 * depth variable and assembles the mass and all momentum equations.
 */
class SWEFVFluxBCBase : public FVFluxBC
{
public:
  static InputParameters validParams();
  SWEFVFluxBCBase(const InputParameters & params);

  void computeResidual(const FaceInfo & fi) override;
  void computeJacobian(const FaceInfo & fi) override;
  void computeResidualAndJacobian(const FaceInfo & fi) override;

protected:
  ADReal computeQpResidual() override final;

  /**
   * State on the outer side of the boundary face
   * @param interior state of the boundary cell
   * @param g gravitational acceleration at the boundary cell
   * @param normal unit normal pointing out of the domain
   * @param face boundary face argument for evaluating functors of prescribed boundary data
   * @param time time state at which the residual is evaluated
   */
  virtual SWE::State<ADReal> ghostState(const SWE::State<ADReal> & interior,
                                        const ADReal & g,
                                        const RealVectorValue & normal,
                                        const Moose::FaceArg & face,
                                        const Moose::StateArg & time) const = 0;

  /// What to add to the global system
  enum class Assemble
  {
    RESIDUAL,
    JACOBIAN,
    BOTH
  };

  /// Compute the boundary face contributions to all three equations and add them
  void assemble(const FaceInfo & fi, Assemble what);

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
  const Real _dry_depth;
};
