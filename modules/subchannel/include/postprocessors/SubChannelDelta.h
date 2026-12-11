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

/**
 * Calculates the overall change of a chosen variable
 * between the inlet and outlet of the subchannel assembly
 */
class SubChannelDelta : public GeneralPostprocessor, public SCMAssemblyInterface
{
public:
  static InputParameters validParams();
  SubChannelDelta(const InputParameters & params);
  virtual void initialize() override {}
  virtual void execute() override;
  virtual void finalize() override;
  virtual Real getValue() const override;

protected:
  /// geometric information
  const SubChannelMesh & _mesh;
  /// variable name
  AuxVariableName const & _variable;
  /// value we want to calculate
  Real _value;
};
