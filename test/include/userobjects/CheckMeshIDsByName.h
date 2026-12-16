//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "GeneralUserObject.h"

/// Check that subdomain and boundary names resolve to the expected IDs on every processor.
class CheckMeshIDsByName : public GeneralUserObject
{
public:
  static InputParameters validParams();
  using GeneralUserObject::GeneralUserObject;

  void initialize() override {}
  void execute() override;
  void finalize() override {}
};
