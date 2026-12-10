//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SCMPinPositions.h"

registerMooseObject("SubChannelApp", SCMPinPositions);

InputParameters
SCMPinPositions::validParams()
{
  InputParameters params = Positions::validParams();
  params.addClassDescription(
      "Create positions at the pin positions in the SubChannel mesh, assembly by assembly for an "
      "SCM core.");

  // Use user-provided ordering
  params.set<bool>("auto_sort") = false;
  // The SCM mesh is replicated, so every rank lists the same positions
  params.set<bool>("auto_broadcast") = false;

  return params;
}

SCMPinPositions::SCMPinPositions(const InputParameters & parameters)
  : Positions(parameters), _scm_mesh(dynamic_cast<const SubChannelMesh *>(&_fe_problem.mesh()))
{
  // This makes this object half as useful. We should lift this
  if (!_scm_mesh)
    mooseError("Can only be used with a subchannel mesh at this time.");

  // Obtain the positions from the mesh
  initialize();
  // Sort if needed (user-specified)
  finalize();
}

void
SCMPinPositions::initialize()
{
  clearPositions();
  // Add the pin positions of every assembly, assembly by assembly
  for (const auto k : make_range(_scm_mesh->getNumAssemblies()))
    for (const auto i_pin : make_range(_scm_mesh->getNumOfPins(k)))
      _positions.push_back(Point(*_scm_mesh->getPinNode(i_pin, 0, k)));

  _initialized = true;
}
