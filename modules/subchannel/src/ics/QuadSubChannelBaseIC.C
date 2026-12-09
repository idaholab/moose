//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "QuadSubChannelBaseIC.h"
#include "QuadSubChannelMesh.h"
#include "FEProblemBase.h"

InputParameters
QuadSubChannelBaseIC::validParams()
{
  return InitialCondition::validParams();
}

QuadSubChannelBaseIC::QuadSubChannelBaseIC(const InputParameters & params)
  : InitialCondition(params),
    _mesh(getMesh(_fe_problem.mesh())),
    _assembly_id_index(_fe_problem.mesh().getMesh().has_elem_integer("assembly_id")
                           ? _fe_problem.mesh().getMesh().get_elem_integer_index("assembly_id")
                           : libMesh::invalid_uint)
{
}

unsigned int
QuadSubChannelBaseIC::assembly() const
{
  if (_assembly_id_index == libMesh::invalid_uint)
    return 0;
  return _current_elem->get_extra_integer(_assembly_id_index);
}

const QuadSubChannelMesh &
QuadSubChannelBaseIC::getMesh(const MooseMesh & mesh) const
{
  const auto m = dynamic_cast<const QuadSubChannelMesh *>(&mesh);
  if (m)
    return dynamic_cast<const QuadSubChannelMesh &>(mesh);
  else
    mooseError(name(),
               ": This initial condition works only with quadrilateral mesh. Update your input "
               "file to use [QuadSubChannelMesh] block for mesh.");
}
