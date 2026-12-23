//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ElementPostprocessor.h"

/**
 * Largest time step that satisfies the CFL condition of the shallow water equations in every wet
 * cell, for use with PostprocessorDT.
 */
class SWECFLTimeStepSize : public ElementPostprocessor
{
public:
  static InputParameters validParams();
  SWECFLTimeStepSize(const InputParameters & parameters);

  virtual void initialize() override;
  virtual void execute() override;
  virtual void threadJoin(const UserObject & y) override;
  virtual void finalize() override;
  virtual Real getValue() const override;

protected:
  /// Courant number
  const Real _cfl;

  /// Conserved variables h, hu, hv
  const Moose::Functor<Real> & _h;
  const Moose::Functor<Real> & _hu;
  const Moose::Functor<Real> & _hv;
  /// z-momentum, or nullptr on planar meshes
  const Moose::Functor<Real> * const _hw;
  /// Gravitational acceleration
  const Moose::Functor<Real> & _g;

  /// Water depth at or below which a cell is dry and does not limit the time step
  const Real _dry_depth;

  /// Time step size
  Real _dt;
};
