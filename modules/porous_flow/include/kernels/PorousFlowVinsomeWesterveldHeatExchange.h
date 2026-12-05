//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "PorousFlowLumpedKernelBase.h"
#include "PorousFlowDictator.h"

/**
 * Conductive heat exchange between a lower-dimensional fracture and the matrix on its faces,
 * computed from the matrix heat content I = int (T - T_ref) dz that
 * PorousFlowPorosityVinsomeWesterveld calculates using the method of Vinsome and Westerveld (1980).
 *
 * The heat flowing from the matrix into the fracture, per unit fracture area and per face, is
 * -(rho c)_m dI/dt, so this Kernel adds
 *
 * residual = number_of_faces * (rho c)_m * (I - I_old) / dt
 *
 * to the energy equation of the fracture.  It is lumped to the nodes.  Because the same I
 * controls the thermal opening of the fracture, the heat gained by the fluid equals the heat lost
 * by the matrix.
 */
class PorousFlowVinsomeWesterveldHeatExchange : public PorousFlowLumpedKernelBase
{
public:
  static InputParameters validParams();

  PorousFlowVinsomeWesterveldHeatExchange(const InputParameters & parameters);

protected:
  virtual Real computeQpResidual() override;
  virtual Real computeQpJacobian() override;
  virtual Real computeQpOffDiagJacobian(unsigned int jvar) override;

  /**
   * Derivative of the residual with respect to PorousFlow variable number pvar
   * @param pvar take the derivative of the residual wrt this PorousFlow variable
   */
  Real computeQpJac(unsigned int pvar) const;

  /// PorousFlowDictator UserObject
  const PorousFlowDictator & _dictator;

  /// Whether the Variable for this Kernel is a PorousFlow variable according to the Dictator
  const bool _var_is_porflow_var;

  /// Volumetric heat capacity of the matrix, (rho c)_m, in J/m^3/K
  const Real _rho_c;

  /// Number of fracture faces in contact with the matrix (2 for a fracture inside the matrix)
  const Real _num_faces;

  /// Heat content of the matrix adjacent to the fracture, at the nodes (K.m)
  const MaterialProperty<Real> & _heat_content;

  /// Old value of the heat content
  const MaterialProperty<Real> & _heat_content_old;

  /// d(heat content)/d(PorousFlow variable), at the nodes
  const MaterialProperty<std::vector<Real>> & _dheat_content_dvar;
};
