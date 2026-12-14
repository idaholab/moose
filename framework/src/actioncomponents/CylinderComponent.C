//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

// MOOSE includes
#include "CylinderComponent.h"
#include "RotationMatrix.h"

registerMooseAction("MooseApp", CylinderComponent, "add_mesh_generator");
// Sets the RZ coordinate system on the cylinder blocks
registerMooseAction("MooseApp", CylinderComponent, "setup_component");
// Required by ComponentPhysicsInterface
registerMooseAction("MooseApp", CylinderComponent, "init_component_physics");
// Required by ComponentMaterialPropertyInterface
registerMooseAction("MooseApp", CylinderComponent, "add_material");
// Required by ComponentInitialConditionInterface
registerMooseAction("MooseApp", CylinderComponent, "check_integrity");
registerActionComponent("MooseApp", CylinderComponent);

InputParameters
CylinderComponent::validParams()
{
  InputParameters params = ActionComponent::validParams();
  params += ComponentPhysicsInterface::validParams();
  params += ComponentMaterialPropertyInterface::validParams();
  params += ComponentInitialConditionInterface::validParams();
  params += ComponentBoundaryConditionInterface::validParams();
  params += ComponentMeshTransformHelper::validParams();
  params.addClassDescription("Cylindrical component.");
  MooseEnum dims("0 1 2 3");
  params.addRequiredParam<MooseEnum>("dimension",
                                     dims,
                                     "Dimension of the cylinder. 0 for a point (not implemented), "
                                     "1 for an (axial) 1D line, 2 for a 2D cylinder, and 3 for "
                                     "a 3D cylinder");
  params.addParam<bool>("use_RZ_coordinates",
                        false,
                        "Whether to use RZ coordinates. Only supported for a 2D cylinder, which is "
                        "then meshed over a radius of (0, R) rather than the (-R, R) diameter "
                        "used in XY coordinates");
  params.addParam<SubdomainName>("block", "Block name for the cylinder");

  // Geometry
  params.addRequiredRangeCheckedParam<Real>("radius", "radius>0", "Radius of the cylinder");
  params.addRequiredRangeCheckedParam<Real>("length", "length>0", "Length/Height of the cylinder");
  params.addParam<bool>("position_is_bottom_center",
                        true,
                        "Whether the 'position' parameter gives the position of the bottom-center "
                        "of the cylinder. Only used in 3D");

  // Discretization
  params.addRangeCheckedParam<std::vector<unsigned int>>(
      "n_radial",
      {1},
      "n_radial > 0",
      "Number of radial elements (per ring if multiple values specified). All rings are lumped at "
      "this time.");
  // TODO: Specify the ring radii and subdomains as well
  params.addRequiredRangeCheckedParam<unsigned int>(
      "n_axial", "n_axial>0", "Number of axial elements of the cylinder");
  params.addRangeCheckedParam<unsigned int>(
      "n_sectors",
      "n_sectors>0",
      "Number of azimuthal sectors in each quadrant of cylinder face. Only used in 3D");
  params.addParamNamesToGroup("n_radial n_axial n_sectors", "Discretization");

  // Boundary layers
  params.addRangeCheckedParam<Real>("boundary_layer_width",
                                    "boundary_layer_width>=0",
                                    "The width of the radial boundary layer (if assigned).");
  params.addParam<unsigned int>(
      "n_boundary_layers",
      1,
      "The number of radial boundary layers. Only active if boundary_layer_width is specified");
  params.addParamNamesToGroup("boundary_layer_width n_boundary_layers", "Radial boundary layer");

  return params;
}

CylinderComponent::CylinderComponent(const InputParameters & params)
  : ActionComponent(params),
    ComponentPhysicsInterface(params),
    ComponentMaterialPropertyInterface(params),
    ComponentInitialConditionInterface(params),
    ComponentBoundaryConditionInterface(params),
    ComponentMeshTransformHelper(params),
    _radius(getParam<Real>("radius")),
    _height(getParam<Real>("length")),
    _offset_position_to_center(getParam<bool>("position_is_bottom_center"))
{
  _dimension = getParam<MooseEnum>("dimension");
  // The other component interfaces add their required task
  addRequiredTask("add_mesh_generator");

  // RZ coordinates are set on the blocks of a 2D mesh spanning a radius, which is not the
  // geometry a 1D or 3D cylinder is meshed with
  if (getParam<bool>("use_RZ_coordinates") && _dimension != 2)
    paramError("use_RZ_coordinates", "Only supported for a 2D cylinder");
}

void
CylinderComponent::addMeshGenerators()
{
  // Set outer boundaries
  if (_dimension == 1)
    _outer_boundaries = {name() + "_bottom_boundary", name() + "_top_boundary"};
  else
    _outer_boundaries = {name() + "_bottom_boundary", name() + "_outer", name() + "_top_boundary"};

  // Create the base mesh for the component using a mesh generator
  if (_dimension == 0)
    paramError("dimension", "0D cylinder not implemented");
  else if (_dimension == 1 || _dimension == 2)
  {
    InputParameters params = _factory.getValidParams("GeneratedMeshGenerator");
    params.set<MooseEnum>("dim") = _dimension;
    params.set<Real>("xmax") = {getParam<Real>("length")};
    params.set<unsigned int>("nx") = {getParam<unsigned int>("n_axial")};
    params.set<std::string>("boundary_name_prefix") = name();
    if (_dimension == 2)
    {
      params.set<Real>("ymax") = {getParam<Real>("radius")};
      params.set<Real>("ymin") =
          getParam<bool>("use_RZ_coordinates") ? 0 : -getParam<Real>("radius");
      if (!isParamValid("n_radial"))
        paramError("n_radial", "Should be provided for a 2D cylinder");
      params.set<unsigned int>("ny") = getParam<std::vector<unsigned int>>("n_radial")[0];
    }
    else if (isParamSetByUser("n_radial"))
      paramError("n_radial", "Should not be provided for a 1D cylinder");
    if (isParamValid("block"))
    {
      const auto block_name = getParam<SubdomainName>("block");
      params.set<SubdomainName>("subdomain_name") = block_name;
      _blocks.push_back(block_name);
    }
    params.set<bool>("output") = _verbose;
    // Set boundary names to keep them consistent between 1D, 2D and 3D
    // The names are assigned by increasing boundary ID: 'left right' in 1D and
    // 'bottom right top left' in 2D. The cylinder axis is along x.
    params.set<std::string>("boundary_name_prefix") = name();
    const bool use_rz = getParam<bool>("use_RZ_coordinates");
    if (_dimension == 1)
      params.set<std::vector<BoundaryName>>("boundary_names") = {"bottom_boundary", "top_boundary"};
    else
      params.set<std::vector<BoundaryName>>("boundary_names") = {
          use_rz ? "center" : "outer_lower", "top_boundary", "outer", "bottom_boundary"};
    addMeshGenerator("GeneratedMeshGenerator", "base", params);

    // In XY, both sides at y = +/- radius are the lateral surface of the cylinder
    if (_dimension == 2 && !use_rz)
    {
      InputParameters rename_params = _factory.getValidParams("RenameBoundaryGenerator");
      rename_params.set<MeshGeneratorName>("input") = _mg_names.back();
      rename_params.set<std::vector<BoundaryName>>("old_boundary") = {name() + "_outer_lower"};
      rename_params.set<std::vector<BoundaryName>>("new_boundary") = {name() + "_outer"};
      addMeshGenerator("RenameBoundaryGenerator", "merge_outer", rename_params);
    }
  }
  else if (_dimension == 3)
  {
    if (!isParamValid("n_axial"))
      paramError("n_axial", "Should be provided for a 3D cylinder");
    if (!isParamValid("n_sectors"))
      paramError("n_sectors", "Should be provided in 3D");

    // create circular face
    InputParameters circle_params = _factory.getValidParams("ConcentricCircleMeshGenerator");
    circle_params.set<bool>("preserve_volumes") = true;
    circle_params.set<bool>("has_outer_square") = false;
    auto ring_disc_vec = getParam<std::vector<unsigned int>>("n_radial");
    // TODO: multi-ring support
    ring_disc_vec = {std::accumulate(ring_disc_vec.begin(), ring_disc_vec.end(), (unsigned int)0)};
    if (isParamValid("boundary_layer_width"))
    {
      Real inner_radius = getParam<Real>("radius") - getParam<Real>("boundary_layer_width");
      circle_params.set<std::vector<Real>>("radii") = {inner_radius, getParam<Real>("radius")};
      ring_disc_vec.push_back(getParam<unsigned int>("n_boundary_layers"));
    }
    else
      circle_params.set<std::vector<Real>>("radii") = {getParam<Real>("radius")};
    circle_params.set<std::vector<unsigned int>>("rings") = ring_disc_vec;

    circle_params.set<unsigned int>("num_sectors") = getParam<unsigned int>("n_sectors");
    if (isParamValid("block"))
    {
      // The concentric circle generator creates one subdomain per radius, so the boundary layer
      // gets its own subdomain
      const auto block_name = getParam<SubdomainName>("block");
      std::vector<SubdomainName> block_names = {block_name};
      if (isParamValid("boundary_layer_width"))
        block_names.push_back(block_name + "_boundary_layer");
      circle_params.set<std::vector<SubdomainName>>("subdomain_name") = block_names;
      _blocks.insert(_blocks.end(), block_names.begin(), block_names.end());
    }
    circle_params.set<std::string>("boundary_name_prefix") = name() + "_";
    addMeshGenerator("ConcentricCircleMeshGenerator", "circle_base", circle_params);

    // rotate to have extrusion axis be along x-axis
    // NOTE: this is re-rotated by the ComponentMeshTransformHelper
    InputParameters rotate_params = _factory.getValidParams("TransformGenerator");
    rotate_params.set<MeshGeneratorName>("input") = _mg_names.back();
    rotate_params.set<MooseEnum>("transform") = "ROTATE_EXT";
    RealVectorValue angles(-90, -90, 90);
    rotate_params.set<RealVectorValue>("vector_value") = angles;
    addMeshGenerator("TransformGenerator", "3D_init_rotate", rotate_params);

    // extrude the surface
    InputParameters ext_params = _factory.getValidParams("AdvancedExtruderGenerator");
    ext_params.set<std::vector<unsigned int>>("num_layers") = {getParam<unsigned int>("n_axial")};
    ext_params.set<MeshGeneratorName>("input") = _mg_names.back();
    ext_params.set<std::vector<Real>>("heights") = {_height};
    ext_params.set<BoundaryName>("bottom_boundary") = name() + "_bottom_boundary";
    ext_params.set<BoundaryName>("top_boundary") = name() + "_top_boundary";

    // the output is rotated
    const Point default_direction(1, 0, 0);
    ext_params.set<Point>("direction") = default_direction;
    addMeshGenerator("AdvancedExtruderGenerator", "base", ext_params);
  }
  _top_mg_name = _mg_names.back();

  ComponentMeshTransformHelper::addMeshGenerators();
  setOwnMeshMeshGeneratorName(_mg_names.back());
}

void
CylinderComponent::setupComponent()
{
  if (_dimension == 2 && getParam<bool>("use_RZ_coordinates"))
  {
    if (_rotation)
      paramError("rotation", "Rotation + 2D RZ cylinder not implemented");
    if (_blocks.empty())
      paramError("block", "Should be specified to use RZ coordinates");

    auto & mesh = *_awh.getMesh();

    // setCoordSystem() applies a single coordinate system to every subdomain, so we pass the
    // coordinate system of every subdomain, keeping the current one outside of the cylinder
    std::vector<SubdomainName> blocks;
    MultiMooseEnum coord_types("XYZ RZ RSPHERICAL");
    const auto cylinder_ids_vec = mesh.getSubdomainIDs(_blocks);
    const std::set<SubdomainID> cylinder_ids(cylinder_ids_vec.begin(), cylinder_ids_vec.end());
    for (const auto sid : mesh.meshSubdomains())
    {
      blocks.push_back(std::to_string(sid));
      if (cylinder_ids.count(sid))
        coord_types.setAdditionalValue("RZ");
      else
        switch (mesh.getCoordSystem(sid))
        {
          case Moose::COORD_XYZ:
            coord_types.setAdditionalValue("XYZ");
            break;
          case Moose::COORD_RZ:
            coord_types.setAdditionalValue("RZ");
            break;
          case Moose::COORD_RSPHERICAL:
            coord_types.setAdditionalValue("RSPHERICAL");
            break;
        }
    }
    mesh.setCoordSystem(blocks, coord_types);

    // The axis goes through the position of the cylinder, along its direction. Without a
    // direction, the cylinder mesh is generated along the x-axis
    const RealVectorValue axis = _direction ? *_direction : RealVectorValue(1, 0, 0);
    mesh.setGeneralAxisymmetricCoordAxes(
        _blocks,
        std::vector<std::pair<Point, RealVectorValue>>(_blocks.size(), {translation(), axis}));
  }
}

void
CylinderComponent::checkIntegrity()
{
  ComponentInitialConditionInterface::checkIntegrity();
  ComponentBoundaryConditionInterface::checkIntegrity();
}

Point
CylinderComponent::translation() const
{
  // The 1D or 2D RZ cylinders are naturally centered
  if (!_offset_position_to_center || (_dimension <= 2 || getParam<bool>("use_RZ_coordinates")))
    return ComponentMeshTransformHelper::translation();

  auto input_translation = ComponentMeshTransformHelper::translation();
  // The translation will be applied after the rotation, we need to translate by the rotated radius
  // There are two options for specifying rotations / translations
  if (_rotation)
    paramError("position_is_bottom_center",
               "Rotation + offset cylinder to center not implemented. Use 'direction' instead");

  const auto rotation_matrix =
      _direction
          ? RotationMatrix::rodriguesRotationMatrix<false>(RealVectorValue(1, 0, 0), *_direction)
          : RealTensorValue(1, 0, 0, 0, 1, 0, 0, 0, 1);
  input_translation -= rotation_matrix * Point(_radius, 0, 0);

  return input_translation;
}
