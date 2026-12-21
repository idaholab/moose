//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "SubChannel1PhaseProblem.h"

#include <array>

class TriSubChannel1PhaseProblem;
class TriSubChannelMesh;
/**
 * Triangular subchannel solver
 */
class TriSubChannel1PhaseProblem : public SubChannel1PhaseProblem
{
public:
  TriSubChannel1PhaseProblem(const InputParameters & params);

  virtual ~TriSubChannel1PhaseProblem();

  /**
   * Weights of the second-order three-point derivative d/dz at axial node iz. The derivative is
   * sum_m weights[m] * h(first + m). It is central (first = iz - 1) at interior nodes and one-sided
   * (first = 0) at the inlet node iz = 0.
   */
  std::pair<unsigned int, std::array<Real, 3>> computeAxialGradientWeights(unsigned int iz) const;

protected:
  virtual void initializeSolution() override;
  virtual Real computeAddedHeatPin(unsigned int i_ch, unsigned int iz) const override;
  virtual Real getSubChannelPeripheralDuctWidth(unsigned int i_ch) const override;
  /// Conduction diffusivity k / cp at a node, which turns the conductive heat flux into an
  /// enthalpy gradient
  Real computeConductionDiffusivity(const Node * node) const;
  virtual void solveh(int iblock) override;
  PetscErrorCode cleanUp();
  TriSubChannelMesh & _tri_sch_mesh;
  // Extra objects for heat conduction, which is important with metal coolants
  Mat _hc_axial_heat_conduction_mat;
  Vec _hc_axial_heat_conduction_rhs;
  Mat _hc_radial_heat_conduction_mat;
  Vec _hc_radial_heat_conduction_rhs;
  Mat _hc_sweep_enthalpy_mat;
  Vec _hc_sweep_enthalpy_rhs;

public:
  static InputParameters validParams();
};
