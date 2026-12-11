//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "InputParameters.h"

class MooseObject;

/**
 * Interface for SCM objects that act on one assembly of a core. It adds the "assembly"
 * parameter, which is 0 for a single assembly.
 */
class SCMAssemblyInterface
{
public:
  static InputParameters validParams();

  SCMAssemblyInterface(const MooseObject * moose_object);

protected:
  /// The assembly of a core that this object acts on; 0 for a single assembly
  const unsigned int _scm_assembly;
};
