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
class SubChannelMesh;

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
  /// Whether this rank owns the assembly and so holds its solution
  bool ownsSCMAssembly() const;

  /// The rank that owns the assembly, from which its values are broadcast
  processor_id_type scmAssemblyProcessorId() const;

  /// The assembly of a core that this object acts on; 0 for a single assembly
  const unsigned int _scm_assembly;

private:
  /// The subchannel mesh of the assembly
  const SubChannelMesh & _scm_assembly_mesh;
};
