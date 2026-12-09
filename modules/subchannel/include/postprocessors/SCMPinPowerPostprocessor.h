//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "GeneralPostprocessor.h"
#include "SCMAssemblyInterface.h"
#include "SubChannelMesh.h"

class SubChannel1PhaseProblem;

/**
 * Calculates the total heat rate $[W]$ that goes into the coolant from all the heated fuel pins
 * based on the variable q_prime
 */
class SCMPinPowerPostprocessor : public GeneralPostprocessor, public SCMAssemblyInterface
{
public:
  static InputParameters validParams();
  SCMPinPowerPostprocessor(const InputParameters & params);
  virtual void initialize() override {}
  virtual void execute() override;
  virtual void finalize() override;
  virtual Real getValue() const override;

protected:
  /// geometric information
  const SubChannelMesh & _mesh;
  /// subchannel problem that holds the solution
  const SubChannel1PhaseProblem & _scm_problem;
  /// value we want to calculate
  Real _value;
};
