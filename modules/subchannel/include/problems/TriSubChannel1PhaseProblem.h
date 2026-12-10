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

protected:
  virtual void initializeSolution() override;
  virtual Real
  computeAddedHeatPin(unsigned int i_ch, unsigned int iz, unsigned int assembly) const override;
  virtual Real getSubChannelPeripheralDuctWidth(unsigned int i_ch,
                                                unsigned int assembly) const override;
  /// Conduction diffusivity k / cp at a node, which turns the conductive heat flux into an
  /// enthalpy gradient
  Real computeConductionDiffusivity(const Node * node) const;
  virtual void solveh(int iblock) override;
  PetscErrorCode cleanUp();
  /// Create the heat conduction matrices and vectors, sized for the solved assembly
  void createTriSolverStorage();
  void resizeSolverStorage() override;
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
