//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ComponentMeshTransformHelper.h"
#include "RotationMatrix.h"
#include "Factory.h"
#include "MooseApp.h"

InputParameters
ComponentMeshTransformHelper::validParams()
{
  auto params = ComponentMeshGenerationHelper::validParams();

  // If your component is 0D, you should make these two parameters private!
  params.addParam<RealVectorValue>(
      "rotation",
      "Rotation angles (XZX convention, in degrees NOT radians) to rotate the "
      "mesh of this component with. Note that this rotation "
      "is applied before the translation.");
  params.addParam<RealVectorValue>(
      "direction",
      "Direction to orient the component mesh with, assuming it is initially oriented along the "
      "X-axis (1, 0, 0). Note that this rotation is applied before the translation. Note that "
      "specifying the direction is an alternative to specifying the 'rotation'");
  // Position is widely applicable to components
  params.addParam<Point>(
      "position", Point(0., 0., 0.), "Vector to translate the mesh of this component by.");

  params.addParamNamesToGroup("rotation direction position",
                              "Position and orientation of the component");
  return params;
}

ComponentMeshTransformHelper::ComponentMeshTransformHelper(const InputParameters & params)
  : ActionComponent(params),
    ComponentMeshGenerationHelper(params),
    _rotation(queryParam<RealVectorValue>("rotation")),
    _direction(queryParam<RealVectorValue>("direction")),
    _translation(getParam<Point>("position"))
{
  addRequiredTask("add_mesh_generator");
  // A derived component may reuse the 'rotation' parameter for another type, e.g. a roll angle
  // about its axis, which is compatible with the direction
  if (_rotation)
    checkSecondParamNotSetIfFirstOneSet("rotation", "direction");
}

void
ComponentMeshTransformHelper::addMeshGenerators()
{
  // Rotate the mesh as desired
  if (_rotation || _direction)
  {
    InputParameters params = _factory.getValidParams("TransformGenerator");
    params.set<MeshGeneratorName>("input") = _mg_names.back();

    if (_rotation)
    {
      params.set<MooseEnum>("transform") = "ROTATE";
      params.set<RealVectorValue>("vector_value") = *_rotation;
    }
    else
    {
      params.set<MooseEnum>("transform") = "ROTATE_WITH_MATRIX";

      RealVectorValue angles;
      const auto rotation_matrix =
          RotationMatrix::rodriguesRotationMatrix<false>(RealVectorValue(1, 0, 0), *_direction);
      params.set<RealTensorValue>("rotation_matrix") = rotation_matrix;
    }
    addMeshGenerator("TransformGenerator", "rotated", params);
  }

  // Add a translation
  {
    InputParameters params = _factory.getValidParams("TransformGenerator");
    params.set<MeshGeneratorName>("input") = _mg_names.back();
    params.set<MooseEnum>("transform") = "TRANSLATE";
    params.set<RealVectorValue>("vector_value") = getParam<Point>("position");
    addMeshGenerator("TransformGenerator", "translated", params);
  }

  setCurrentTopLevelMeshGeneratorName(_mg_names.back());
}
