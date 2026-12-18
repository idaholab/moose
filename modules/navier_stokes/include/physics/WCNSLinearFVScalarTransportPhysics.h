//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "WCNSFVScalarTransportPhysicsBase.h"

/**
 * Creates all the objects needed to solve the Navier Stokes scalar transport equations
 * using the linear finite volume weakly-compressible discretization (WCNSFV)
 */
class WCNSLinearFVScalarTransportPhysics : public WCNSFVScalarTransportPhysicsBase
{
public:
  static InputParameters validParams();

  WCNSLinearFVScalarTransportPhysics(const InputParameters & parameters);

protected:
  virtual void addFVInterpolationMethods() override;

  /**
   * Return the functor scaled by the porosity for porous flow, the functor itself otherwise
   * @param functor functor or number to scale
   */
  MooseFunctorName fluidFractionScaled(const MooseFunctorName & functor);

  /// The type of the kernel advecting the scalars
  virtual std::string scalarAdvectionKernelType() const { return "LinearFVScalarAdvection"; }

private:
  virtual void addSolverVariables() override;

  /**
   * Functions adding kernels for the incompressible / weakly-compressible scalar transport
   * equation
   * If the material properties are not constant, some of these can be used for
   * weakly-compressible simulations as well.
   */
  virtual void addScalarTimeKernels() override;
  virtual void addScalarDiffusionKernels() override;
  virtual void addScalarAdvectionKernels() override;
  virtual void addScalarSourceKernels() override;

  /// Functions adding boundary conditions for the incompressible simulation.
  /// These are used for weakly-compressible simulations as well.
  virtual void addScalarInletBC() override;
  virtual void addScalarWallBC() override {};
  virtual void addScalarOutletBC() override;

  virtual unsigned short getNumberAlgebraicGhostingLayersNeeded() const override;
};
