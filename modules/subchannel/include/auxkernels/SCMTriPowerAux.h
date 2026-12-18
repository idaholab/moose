//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "AuxKernel.h"
#include "SubChannelMesh.h"

class TriSubChannelMesh;

/**
 * Sets the axial heat rate for each pin according to a radial power distribution and a user defined
 * axial power shape for hexagonal fuel assemblies.
 */
class SCMTriPowerAux : public AuxKernel
{
public:
  SCMTriPowerAux(const InputParameters & params);
  virtual Real computeValue() override;
  virtual void initialSetup() override;
  virtual void timestepSetup() override;

protected:
  const TriSubChannelMesh & _triMesh;
  /// The total power of each assembly
  std::vector<const PostprocessorValue *> _power;
  /// The names of the radial power profile files, one per assembly or one shared by all
  const std::vector<std::string> & _filename;
  /// The relative pin power of each assembly
  std::vector<Eigen::MatrixXd> _power_dis;
  const Function & _axial_heat_rate;
  /// Whether to print the per-pin power correction every time it is computed
  const bool _verbose;
  /// Trapezoidal integral of the axial power shape over each pin of each assembly on the SCM
  /// axial grid [m]
  std::vector<Eigen::MatrixXd> _shape_integral;
  /// Index of the "assembly_id" extra element integer, if the mesh has one
  const unsigned int _assembly_id_index;

  /// Compute the trapezoidal integral of the axial power shape over each pin of assembly \p k
  void computeShapeIntegral(unsigned int k);
  /// The assembly of the current node: the "assembly_id" of its elements, or 0 without one
  unsigned int nodeAssembly();

public:
  static InputParameters validParams();
};
