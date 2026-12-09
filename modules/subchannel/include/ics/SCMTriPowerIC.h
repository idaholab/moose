//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "TriSubChannelBaseIC.h"

class TriSubChannelMesh;

/**
 * Sets the axial heat rate for each pin according to a radial power distribution and a user defined
 * axial power shape for hexagonal fuel assemblies.
 */
class SCMTriPowerIC : public TriSubChannelBaseIC
{
public:
  SCMTriPowerIC(const InputParameters & params);
  Real value(const Point & p) override;

  virtual void initialSetup() override;

protected:
  /// Compute the reference linear heat rate and the power correction of assembly \p k
  void computeAssemblyCorrection(unsigned int k);

  /// The total power of each assembly, or one shared by all assemblies
  std::vector<const PostprocessorValue *> _power;
  /// The names of the radial power profile files, one per assembly or one shared by all
  const std::vector<std::string> & _filename;
  /// The relative pin power of each assembly
  std::vector<Eigen::MatrixXd> _power_dis;
  const Function & _axial_heat_rate;
  /// Average linear heat rate over the whole pin of each assembly [W/m]
  std::vector<Eigen::MatrixXd> _ref_qprime;
  /// Actual pin power of each assembly [W]
  std::vector<Eigen::MatrixXd> _ref_power;
  /// The correction that will be applied to the estimated calculation of each assembly [unitless]
  std::vector<Eigen::MatrixXd> _pin_power_correction;
  /// The total estimated power of each pin of each assembly [W]
  std::vector<Eigen::MatrixXd> _estimate_power;

public:
  static InputParameters validParams();
};
