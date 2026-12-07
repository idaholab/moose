//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "RigidBodyNullSpace.h"
#include "FEProblemBase.h"
#include "MooseMesh.h"
#include "MooseVariableBase.h"
#include "NonlinearSystemBase.h"

#include "libmesh/parallel_algebra.h"

registerMooseObject("SolidMechanicsApp", RigidBodyNullSpace);

InputParameters
RigidBodyNullSpace::validParams()
{
  InputParameters params = NullSpace::validParams();
  params.addClassDescription(
      "The rigid body modes of the displacements in the reference configuration. They span the "
      "nullspace of the stiffness matrix of an unconstrained body, and the near nullspace that "
      "algebraic multigrid needs for elasticity.");
  params.renameParam("variables",
                     "displacements",
                     "The displacement variables of one nonlinear system, one per mesh dimension "
                     "in coordinate order");
  return params;
}

RigidBodyNullSpace::RigidBodyNullSpace(const InputParameters & parameters) : NullSpace(parameters)
{
  auto & mesh = _nl.feProblem().mesh();
  const auto dim = mesh.dimension();
  if (_variables.size() != dim)
    paramError("displacements",
               "The number of displacement variables must equal the mesh dimension, ",
               dim,
               ".");

  if (mesh.usingGeneralAxisymmetricCoordAxes())
    paramError("displacements",
               "General axisymmetric coordinate axes are not supported. Use 'rz_coord_axis'.");
  const auto & blocks = _nl.getVariable(0, _variables.front()).blockIDs();
  const auto coord_sys = mesh.getCoordSystem(*blocks.begin());
  for (const auto block : blocks)
    if (mesh.getCoordSystem(block) != coord_sys)
      paramError("displacements",
                 "The subdomains of the displacements must have one coordinate system.");

  switch (coord_sys)
  {
    case Moose::COORD_XYZ:
      for (const auto a : make_range(dim))
      {
        _translations.push_back(a);
        for (const auto b : make_range(a + 1, dim))
          _rotations.emplace_back(a, b);
      }
      break;

    case Moose::COORD_RZ:
    {
      // A radial translation strains the body in the hoop direction, and a rotation in the r-z
      // plane is not axisymmetric. Only the axial translation is rigid.
      const auto axial = 1 - mesh.getAxisymmetricRadialCoord();
      if (axial >= dim)
        paramError("displacements", "Axisymmetric coordinates need a displacement along the axis.");
      _translations.push_back(axial);
      break;
    }

    default:
      paramError("displacements",
                 "Spherical coordinates have no rigid body modes: a radial displacement strains "
                 "the body in the hoop directions.");
  }
}

void
RigidBodyNullSpace::setupModes()
{
  const auto & sys = _nl.system();
  const auto sys_num = sys.number();
  const auto var_num = sys.variable_number(_variables.front());

  _centroid = Point();
  Real num_nodes = 0;
  for (const auto * const node : _nl.feProblem().mesh().getMesh().local_node_ptr_range())
    if (node->n_comp(sys_num, var_num))
    {
      _centroid += *node;
      ++num_nodes;
    }
  _communicator.sum(_centroid);
  _communicator.sum(num_nodes);
  if (num_nodes)
    _centroid /= num_nodes;
}

Real
RigidBodyNullSpace::value(const unsigned int mode,
                          const unsigned int i,
                          const Point & p,
                          const THREAD_ID /*tid*/) const
{
  if (mode < _translations.size())
    return i == _translations[mode];

  const auto [a, b] = _rotations[mode - _translations.size()];
  if (i == a)
    return -(p(b) - _centroid(b));
  if (i == b)
    return p(a) - _centroid(a);
  return 0;
}
