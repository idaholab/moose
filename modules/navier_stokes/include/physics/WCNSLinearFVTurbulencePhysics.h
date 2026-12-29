//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "WCNSFVTurbulencePhysicsBase.h"
#include "NS.h"

/**
 * Creates all the objects needed to add a turbulence model to an incompressible /
 * weakly-compressible Navier Stokes finite volume flow simulation
 */
class WCNSLinearFVTurbulencePhysics : public WCNSFVTurbulencePhysicsBase
{
public:
  static InputParameters validParams();

  WCNSLinearFVTurbulencePhysics(const InputParameters & parameters);

protected:
  virtual void initializePhysicsAdditional() override;
  unsigned short getNumberAlgebraicGhostingLayersNeeded() const override;
  virtual void checkIntegrity() const override;

  virtual void addSolverVariables() override;
  virtual void addFVInterpolationMethods() override;
  virtual void addFVKernels() override;
  virtual void addFVBCs() override;
  virtual void addFunctorMaterials() override;

  /**
   * Functions adding kernels for the k-epsilon to the k-epsilon equations
   */
  virtual void addKEpsilonTimeDerivatives();
  virtual void addKEpsilonAdvection();
  virtual void addKEpsilonDiffusion();
  virtual void addKEpsilonSink();

  /**
   * Type of the object discretizing a transport term of the epsilon equation. Lets a derived
   * Physics substitute a specialization of the time derivative, advection and diffusion kernels
   * @param base_type the kernel type this Physics would use by default
   */
  virtual std::string tkedTransportKernelType(const std::string & base_type) const;

  /**
   * Sets the parameters a derived Physics needs on every transport kernel of the epsilon equation
   * @param params parameters of the transport kernel being created
   */
  virtual void setTKEDTransportKernelParams(InputParameters & params) const;
};
