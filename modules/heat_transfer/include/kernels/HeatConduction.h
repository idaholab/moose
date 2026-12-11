//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "Diffusion.h"
#include "Material.h"

// Forward Declarations
class HeatConductionKernel;

/**
 * Note: This class is named HeatConductionKernel instead of HeatConduction
 * to avoid a clash with the HeatConduction namespace.  It is registered
 * as HeatConduction, which means it can be used by that name in the input
 * file.
 */
class HeatConductionKernel : public Diffusion
{
public:
  static InputParameters validParams();

  HeatConductionKernel(const InputParameters & parameters);

protected:
  virtual Real computeQpResidual() override;

  virtual Real computeQpJacobian() override;

  /**
   * Derivative with respect to the displacements that move the displaced mesh, through the
   * current gradients, volume element and coordinate transformation factor
   */
  virtual Real computeQpOffDiagJacobian(unsigned int jvar) override;

private:
  const MaterialProperty<Real> & _thermal_conductivity;
  const MaterialProperty<Real> * const _thermal_conductivity_dT;

  /// Numbers of the displacement variables that move the mesh, indexed by direction
  /// (libMesh::invalid_uint for a displacement that is not in this kernel's system)
  std::vector<unsigned int> _disp_num;
};
