//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "LibmeshDirichletBCBase.h"

#include "MooseVariableFE.h"

#include "libmesh/fe_interface.h"

const std::string LibmeshDirichletBCBase::marker_param = "_libmesh_dirichlet_bc";

InputParameters
LibmeshDirichletBCBase::validParams()
{
  InputParameters params = MooseObject::validParams();
  params += BoundaryRestrictableRequired::validParams();

  params.addRequiredParam<NonlinearVariableName>(
      "variable", "The name of the variable this boundary condition constrains");

  // libMesh owns the constraint once it is registered, and adding or removing one changes which
  // degrees of freedom are unknowns, so these objects cannot be switched on and off
  params.suppressParameter<bool>("enable");

  // Tells FEProblemBase::addBoundaryCondition() to register this with libMesh rather than as a
  // residual object
  params.addPrivateParam<bool>(LibmeshDirichletBCBase::marker_param, true);

  params.registerBase("BoundaryCondition");
  params.registerSystemAttributeName("BoundaryCondition");
  return params;
}

LibmeshDirichletBCBase::LibmeshDirichletBCBase(const InputParameters & parameters)
  : MooseObject(parameters),
    BoundaryRestrictableRequired(this, /*nodal=*/false),
    FunctionInterface(this),
    MooseVariableInterface<Real>(this,
                                 /*nodal=*/false,
                                 "variable",
                                 Moose::VarKindType::VAR_SOLVER,
                                 Moose::VarFieldType::VAR_FIELD_STANDARD),
    _var(*mooseVariable())
{
  // libMesh projects onto the boundary trace of a C0 family only. A C1 family also needs a gradient
  // functor, which a MOOSE boundary condition does not supply. libMesh skips a discontinuous family
  // and rejects a side-discontinuous one.
  if (libMesh::FEInterface::get_continuity(_var.feType()) != libMesh::C_ZERO)
    paramError("variable",
               "This boundary condition is imposed by libMesh's Dirichlet constraint machinery, "
               "which supports only variables whose finite element family has C0 continuity.");
}
