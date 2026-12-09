//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "KokkosLinearSystemContributionObject.h"

#include "FEProblemBase.h"
#include "InputParameters.h"

namespace Moose::Kokkos
{

InputParameters
LinearSystemContributionObject::validParams()
{
  auto params = ::LinearSystemContributionObject::validParams();
  params.addPrivateParam<bool>(MooseBase::kokkos_object_param, true);
  return params;
}

LinearSystemContributionObject::LinearSystemContributionObject(const InputParameters & parameters)
  : MooseObject(parameters),
    SetupInterface(this),
    FunctionInterface(this),
    UserObjectInterface(this),
    TransientInterface(this),
    PostprocessorInterface(this),
    VectorPostprocessorInterface(this, false),
    Restartable(this, getBase() + "s"),
    MeshChangedInterface(parameters),
    TaggingInterface(this),
    MeshHolder(*getCheckedPointerParam<SubProblem *>("_subproblem")->mesh().getKokkosMesh()),
    SystemHolder(getCheckedPointerParam<SystemBase *>("_sys")->feProblem().getKokkosSystems()),
    _fe_problem(*getParam<FEProblemBase *>("_fe_problem_base")),
    _t(TransientInterface::_t)
{
  const auto * const subproblem = getCheckedPointerParam<SubProblem *>("_subproblem");
  _var.init(subproblem->getVariable(0,
                                    getParam<LinearVariableName>("variable"),
                                    Moose::VarKindType::VAR_SOLVER,
                                    Moose::VarFieldType::VAR_FIELD_STANDARD),
            Moose::SOLUTION_TAG);
}

LinearSystemContributionObject::LinearSystemContributionObject(
    const LinearSystemContributionObject & object)
  : MooseObject(object, {}),
    SetupInterface(object, {}),
    FunctionInterface(object, {}),
    UserObjectInterface(object, {}),
    TransientInterface(object, {}),
    PostprocessorInterface(object, {}),
    VectorPostprocessorInterface(object, {}),
    Restartable(object, {}),
    MeshChangedInterface(object, {}),
    TaggingInterface(object, {}),
    MeshHolder(object),
    SystemHolder(object),
    _fe_problem(object._fe_problem),
    _var(object._var),
    _t(object._t)
{
  // Tags may be added to the governing tag sets held by the TaggingInterface later than the time
  // that the primary constructor is run. So it's more robust to build our tag set, immediately
  // before being dispatched to device, from the governing TaggingInterface set instead of relying
  // on copying the tag set from object's \p _vector_tags and \p _matrix_tags arrays.
  // The arrays of the copied object cache the sets, so that a dispatch allocates and copies them
  // only when a set changes.
  object._vector_tags.assignIfChanged(object.getVectorTags({}));
  object._matrix_tags.assignIfChanged(object.getMatrixTags({}));
  _vector_tags = object._vector_tags;
  _matrix_tags = object._matrix_tags;
}

} // namespace Moose::Kokkos
