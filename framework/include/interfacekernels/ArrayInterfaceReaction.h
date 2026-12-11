//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ArrayInterfaceKernel.h"

/**
 * Implements a reaction to establish ReactionRate=k_f*u-k_b*v at interface for array variables.
 * k_f is evaluated on the primary side and k_b on the secondary (neighbor) side. Each can be a
 * scalar, vector, or matrix material property.
 */
class ArrayInterfaceReaction : public ArrayInterfaceKernel
{
public:
  static InputParameters validParams();

  ArrayInterfaceReaction(const InputParameters & parameters);

  virtual void initialSetup() override;

protected:
  virtual void computeQpResidual(Moose::DGResidualType type, RealEigenVector & residual) override;
  virtual RealEigenMatrix computeQpArrayOffDiagJacobian(Moose::DGJacobianType type,
                                                        const MooseVariableFEBase & jvar) override;

  /// scalar forward reaction rate coefficient
  const MaterialProperty<Real> * const _kf;
  /// array forward reaction rate coefficient
  const MaterialProperty<RealEigenVector> * const _kf_array;
  /// matrix forward reaction rate coefficient
  const MaterialProperty<RealEigenMatrix> * const _kf_2d_array;

  /// scalar backward reaction rate coefficient
  const MaterialProperty<Real> * const _kb;
  /// array backward reaction rate coefficient
  const MaterialProperty<RealEigenVector> * const _kb_array;
  /// matrix backward reaction rate coefficient
  const MaterialProperty<RealEigenMatrix> * const _kb_2d_array;
};
