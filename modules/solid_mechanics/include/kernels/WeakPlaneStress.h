//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "Kernel.h"
#include "DerivativeMaterialInterface.h"
#include "RankTwoTensorForward.h"
#include "RankFourTensorForward.h"

class WeakPlaneStress : public DerivativeMaterialInterface<Kernel>
{
public:
  static InputParameters validParams();

  WeakPlaneStress(const InputParameters & parameters);

protected:
  virtual Real computeQpResidual() override;
  virtual Real computeQpJacobian() override;
  virtual Real computeQpOffDiagJacobian(unsigned int jvar) override;

  /// Base name of the material system that this kernel applies to
  const std::string _base_name;

  /// The stress tensor that provides the out-of-plane stress
  const MaterialProperty<RankTwoTensor> & _stress;
  const MaterialProperty<RankFourTensor> & _Jacobian_mult;

  /// The direction of the out-of-plane strain variable
  const unsigned int _direction;

  /// Coupled displacement variables
  const bool _disp_coupled;

  /// Number of displacement variables
  unsigned int _ndisp;

  /// Variable numbers of the displacement variables
  std::vector<unsigned int> _disp_var;

  const bool _temp_coupled;
  const unsigned int _temp_var;

  /// d(strain)/d(temperature), if computed by ComputeThermalExpansionEigenstrain
  std::vector<const MaterialProperty<RankTwoTensor> *> _deigenstrain_dT;

  /// Derivative of the stress with respect to temperature at fixed strain and eigenstrains
  const MaterialProperty<RankTwoTensor> * _dstress_dT = nullptr;

  /// Blocks on which a stress material declares _dstress_dT
  std::set<SubdomainID> _dstress_dT_blocks;
};
