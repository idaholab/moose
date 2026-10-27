//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "HeatStructure2DAC.h"
#include "THMUtils.h"
#include "ActionFactory.h"

#include "DiscreteLineSegmentInterface.h"

#include <numeric>

InputParameters
HeatStructure2DAC::validParams()
{
  InputParameters params = HeatStructureInterfaceAC::validParams();
  params += ComponentMeshTransformHelper::validParams();
  params.addClassDescription("Base class for 2D heat-conducting solid ActionComponents.");

  params.addRequiredParam<std::vector<std::string>>("names", "Name of each transverse region");
  params.addRequiredParam<std::vector<Real>>("widths", "Width of each transverse region [m]");
  params.addRequiredParam<std::vector<unsigned int>>(
      "n_part_elems", "Number of elements of each transverse region");
  params.addParam<std::vector<UserObjectName>>(
      "solid_properties", "Solid properties object name for each transverse region");
  params.addParam<std::vector<Real>>(
      "solid_properties_T_ref",
      {},
      "Density reference temperatures for each transverse region. This is required if "
      "'solid_properties' is provided. The density in each region will be a constant value "
      "computed by evaluating the density function at the reference temperature.");
  params.addParam<Real>("num_rods", 1.0, "Number of rods represented by this heat structure");
  params.addParam<Real>(
      "n_units", 1.0, "Number of units (rods, plates, etc.) represented by this heat structure");
  params.deprecateParam("num_rods", "n_units", "06/01/2027");
  params.addParam<Real>("T_rel_step_tol", 1e-5, "Temperature relative step tolerance");
  params.addParam<Real>("res_tol", 1e-5, "Residual tolerance");

  params.addRequiredRangeCheckedParam<std::vector<Real>>(
      "length", "length > 0", "Length of each axial section of the heat structure [m]");
  params.addRequiredRangeCheckedParam<std::vector<unsigned int>>(
      "n_elems", "n_elems > 0", "Number of elements of each axial section of the heat structure");
  params.addParam<bool>("2nd_order_mesh", false, "Use 2nd order elements in the mesh");
  params.addParam<std::vector<std::string>>(
      "axial_region_names",
      {},
      "Names of the axial sections. This is required if there is more than 1 axial section.");

  params.renameParam("direction",
                     "orientation",
                     "Direction to orient the heat structure with, assuming it is initially "
                     "oriented along the X-axis (1, 0, 0).");

  // As in the classic heat structures, the rotation is a roll angle about the axis of the heat
  // structure instead of the three angles of the helper
  params.remove("rotation");
  params.addParam<Real>("rotation",
                        0.0,
                        "Angle of rotation about the axis of the heat structure [degrees]. This is "
                        "applied before the heat structure is oriented and translated.");

  return params;
}

HeatStructure2DAC::HeatStructure2DAC(const InputParameters & params)
  : ActionComponent(params),
    HeatStructureInterfaceAC(params),
    ComponentMeshTransformHelper(params),
    _widths(getParam<std::vector<Real>>("widths")),
    _n_part_elems(getParam<std::vector<unsigned int>>("n_part_elems")),
    _n_units(getParam<Real>("n_units")),
    _lengths(getParam<std::vector<Real>>("length")),
    _n_elems(getParam<std::vector<unsigned int>>("n_elems")),
    _axial_region_names(getParam<std::vector<std::string>>("axial_region_names")),
    _length(std::accumulate(_lengths.begin(), _lengths.end(), 0.0)),
    _second_order(getParam<bool>("2nd_order_mesh")),
    _has_axial_regions(_lengths.size() > 1 && _axial_region_names.size() == _lengths.size())
{
  _region_names = getParam<std::vector<std::string>>("names");
  _exterior_boundaries = buildExteriorBoundaries();
  THM::informExperimental(*this);
  if (_widths.size() != _region_names.size() || _n_part_elems.size() != _region_names.size())
    paramError("names", "'names', 'widths' and 'n_part_elems' must all be the same size.");
  if (_n_elems.size() != _lengths.size())
    paramError("n_elems",
               "The number of entries in parameter 'n_elems' (",
               _n_elems.size(),
               ") must equal the number of entries of parameter 'length' (",
               _lengths.size(),
               ")");
  if (_axial_region_names.size())
  {
    if (_axial_region_names.size() != _lengths.size())
      paramError("axial_region_names",
                 "The number of entries in parameter 'axial_region_names' (",
                 _axial_region_names.size(),
                 ") must equal the number of entries of parameter 'length' (",
                 _lengths.size(),
                 ")");
  }
  else if (_lengths.size() > 1)
    paramError("length",
               "If there is more than 1 axial region, then the parameter 'axial_region_names' must "
               "be specified.");
  if (isParamValid("solid_properties"))
  {
    const auto sp_names = getParam<std::vector<UserObjectName>>("solid_properties");
    const auto T_ref = getParam<std::vector<Real>>("solid_properties_T_ref");
    if (sp_names.size() != _region_names.size() || T_ref.size() != _region_names.size())
      paramError("solid_properties",
                 "'solid_properties' and 'solid_properties_T_ref' must have as many entries as "
                 "'names'.");
  }

  _dimension = 2;
  for (const auto & region_name : _region_names)
    _blocks.push_back(genName(name(), region_name));

  addRequiredTask("add_mesh_generator");
  addRequiredTask("init_component_physics");
  addRequiredTask("add_material");
  addRequiredTask("check_integrity");
  if (isParamValid("solid_properties"))
  {
    addRequiredTask("add_functor_material");
    addRequiredTask("add_postprocessor");
    addRequiredTask("add_convergence");
  }

  createPhysics(params, _second_order);
}

void
HeatStructure2DAC::addMeshGenerators()
{
  // StackGenerator (multiple regions) and ParsedGenerateSideset (axial regions) are not implemented
  // for distributed meshes
  if (_awh.getMesh()->isDistributedMesh() && (_region_names.size() > 1 || _has_axial_regions))
    mooseError("The heat structure '",
               name(),
               "' does not support distributed mesh with multiple radial regions or axial "
               "regions: it requires StackGenerator and ParsedGenerateSideset, which are not "
               "implemented for distributed meshes.");

  std::vector<MeshGeneratorName> region_mg_names;
  for (unsigned int i = 0; i < _region_names.size(); i++)
  {
    const std::string base_name = genSafeName(name(), _region_names[i], "base");
    InputParameters params = _factory.getValidParams("CartesianMeshGenerator");
    params.set<MooseEnum>("dim") = "2";
    params.set<std::vector<Real>>("dx") = _lengths;
    params.set<std::vector<unsigned int>>("ix") = _n_elems;
    params.set<std::vector<Real>>("dy") = {_widths[i]};
    params.set<std::vector<unsigned int>>("iy") = {_n_part_elems[i]};
    // StackGenerator (unlike CombinerGenerator) does not disambiguate colliding subdomain ids when
    // stitching meshes together, and CartesianMeshGenerator defaults every region to id 0 - so an
    // explicit, unique id per region (the same for each of its axial sections) is required here.
    params.set<std::vector<unsigned int>>("subdomain_id") =
        std::vector<unsigned int>(_lengths.size(), i);
    _app.getMeshGeneratorSystem().addMeshGenerator("CartesianMeshGenerator", base_name, params);
    _mg_names.push_back(base_name);

    // Name the region's subdomain; StackGenerator preserves it
    const std::string block_name = genSafeName(name(), _region_names[i], "block_name");
    InputParameters rename_params = _factory.getValidParams("RenameBlockGenerator");
    rename_params.set<MeshGeneratorName>("input") = base_name;
    rename_params.set<std::vector<SubdomainName>>("old_block") = {std::to_string(i)};
    rename_params.set<std::vector<SubdomainName>>("new_block") = {_blocks[i]};
    _app.getMeshGeneratorSystem().addMeshGenerator(
        "RenameBlockGenerator", block_name, rename_params);
    _mg_names.push_back(block_name);
    region_mg_names.push_back(block_name);
  }

  // Stack the regions along the transverse ('y') direction. All regions were left with their
  // default 'top'/'bottom' boundary names, so StackGenerator can stitch consecutive regions
  // together automatically; the outermost region's 'top' and innermost region's 'bottom' survive
  // un-stitched. StackGenerator requires at least 2 inputs (it indexes into a "rest of the inputs"
  // vector unconditionally), so a single region is instead just translated by the same offset.
  std::string stack_name;
  if (region_mg_names.size() > 1)
  {
    stack_name = genSafeName(name(), "stack");
    InputParameters params = _factory.getValidParams("StackGenerator");
    params.set<MooseEnum>("dim") = "2";
    params.set<std::vector<MeshGeneratorName>>("inputs") = region_mg_names;
    params.set<Real>("bottom_height") = transverseOffset();
    // Keep the interfaces between adjacent regions, and name the ends of the stack
    std::vector<BoundaryName> interfaces;
    for (const auto i : make_range(_region_names.size() - 1))
      interfaces.push_back(genName(name(), _region_names[i], _region_names[i + 1]));
    params.set<std::vector<BoundaryName>>("interface_boundaries") = interfaces;
    params.set<BoundaryName>("new_top_boundary") = genName(name(), "outer");
    params.set<BoundaryName>("new_bottom_boundary") = genName(name(), "inner");
    _app.getMeshGeneratorSystem().addMeshGenerator("StackGenerator", stack_name, params);
  }
  else
  {
    stack_name = genSafeName(name(), "stack");
    InputParameters params = _factory.getValidParams("TransformGenerator");
    params.set<MeshGeneratorName>("input") = region_mg_names[0];
    params.set<MooseEnum>("transform") = "TRANSLATE";
    params.set<RealVectorValue>("vector_value") = RealVectorValue(0, transverseOffset(), 0);
    _app.getMeshGeneratorSystem().addMeshGenerator("TransformGenerator", stack_name, params);
  }
  _mg_names.push_back(stack_name);

  // With a single region, the surviving 'top'/'bottom' boundaries still carry their default names;
  // StackGenerator has already named them in the multiple region case.
  std::string renamed_name = stack_name;
  if (region_mg_names.size() == 1)
  {
    renamed_name = genSafeName(name(), "outer_inner");
    InputParameters params = _factory.getValidParams("RenameBoundaryGenerator");
    params.set<MeshGeneratorName>("input") = stack_name;
    params.set<std::vector<BoundaryName>>("old_boundary") = {"top", "bottom"};
    params.set<std::vector<BoundaryName>>("new_boundary") = {genName(name(), "outer"),
                                                             genName(name(), "inner")};
    _app.getMeshGeneratorSystem().addMeshGenerator("RenameBoundaryGenerator", renamed_name, params);
    _mg_names.push_back(renamed_name);
  }

  // Tag the start/end faces, per region and in aggregate (spanning every region), directly from
  // geometry on the now-stacked mesh - SideSetsAroundSubdomainGenerator before stacking would only
  // have survived for the primary (first) region, the same way subdomain names did not survive
  // for the others (see the RenameBlockGenerator step above).
  std::string current = renamed_name;
  std::vector<std::pair<std::string, std::vector<SubdomainName>>> start_end_blocks;
  for (unsigned int i = 0; i < _region_names.size(); i++)
    start_end_blocks.emplace_back(_region_names[i], std::vector<SubdomainName>{_blocks[i]});
  start_end_blocks.emplace_back("", _blocks);
  for (const auto & name_and_blocks : start_end_blocks)
    for (const auto & side_normal :
         {std::make_pair(std::string("start"), RealVectorValue(-1, 0, 0)),
          std::make_pair(std::string("end"), RealVectorValue(1, 0, 0))})
    {
      const std::string step_name = genSafeName(
          name(), name_and_blocks.first.empty() ? "agg" : name_and_blocks.first, side_normal.first);
      InputParameters params = _factory.getValidParams("SideSetsAroundSubdomainGenerator");
      params.set<MeshGeneratorName>("input") = current;
      params.set<std::vector<SubdomainName>>("block") = name_and_blocks.second;
      params.set<Point>("normal") = side_normal.second;
      params.set<std::vector<BoundaryName>>("new_boundary") = {
          name_and_blocks.first.empty()
              ? genName(name(), side_normal.first)
              : genName(name(), name_and_blocks.first, side_normal.first)};
      _app.getMeshGeneratorSystem().addMeshGenerator(
          "SideSetsAroundSubdomainGenerator", step_name, params);
      _mg_names.push_back(step_name);
      current = step_name;
    }

  if (_has_axial_regions)
  {
    // Axial sections' end positions along the (not yet transformed) axial direction
    std::vector<Real> x_ends;
    Real x = 0;
    for (const auto length : _lengths)
      x_ends.push_back(x += length);

    // Sides of a ParsedGenerateSideset are selected by their centroid, so this tolerance only needs
    // to be small compared to the element size; a relative tolerance on the total length is used.
    const Real x_tol = 1e-8 * _length;

    // Per axial region, the inner and outer boundaries
    for (const auto i : index_range(_axial_region_names))
      for (const auto & side : {"inner", "outer"})
      {
        const std::string step_name = genSafeName(name(), _axial_region_names[i], side);
        InputParameters params = _factory.getValidParams("ParsedGenerateSideset");
        params.set<MeshGeneratorName>("input") = current;
        params.set<std::vector<BoundaryName>>("included_boundaries") = {genName(name(), side)};
        params.set<std::string>("combinatorial_geometry") =
            "x > " + Moose::stringifyExact(x_ends[i] - _lengths[i]) + " & x < " +
            Moose::stringifyExact(x_ends[i]);
        params.set<BoundaryName>("new_sideset_name") =
            genName(name(), _axial_region_names[i], side);
        _app.getMeshGeneratorSystem().addMeshGenerator("ParsedGenerateSideset", step_name, params);
        _mg_names.push_back(step_name);
        current = step_name;
      }

    // Per radial region, the interior axial interfaces between consecutive axial regions. The
    // faces are tagged from the side of the element on the lower-x side of the interface.
    for (const auto i : make_range(_axial_region_names.size() - 1))
      for (const auto j : index_range(_region_names))
      {
        const std::string interface_name =
            _axial_region_names[i] + ":" + _axial_region_names[i + 1];
        const std::string step_name = genSafeName(name(), _region_names[j], interface_name);
        InputParameters params = _factory.getValidParams("ParsedGenerateSideset");
        params.set<MeshGeneratorName>("input") = current;
        params.set<std::vector<SubdomainName>>("included_subdomains") = {_blocks[j]};
        params.set<Point>("normal") = Point(1, 0, 0);
        params.set<std::string>("combinatorial_geometry") =
            "abs(x - " + Moose::stringifyExact(x_ends[i]) + ") < " + Moose::stringifyExact(x_tol);
        params.set<BoundaryName>("new_sideset_name") =
            genName(name(), _region_names[j], interface_name);
        _app.getMeshGeneratorSystem().addMeshGenerator("ParsedGenerateSideset", step_name, params);
        _mg_names.push_back(step_name);
        current = step_name;
      }
  }

  // Every region's own default 'left'/'right' boundary tags (never renamed - see above) are left
  // dangling once the aggregate/per-region start/end boundaries have been derived from geometry.
  // They are redundant (each spans the same faces as one of the boundaries just derived) and,
  // being unprefixed, collide by name with every other heat structure's own leftover 'left'/
  // 'right' tags once multiple instances are combined into one simulation - so delete them here.
  {
    const std::string step_name = genSafeName(name(), "cleanup");
    InputParameters params = _factory.getValidParams("BoundaryDeletionGenerator");
    params.set<MeshGeneratorName>("input") = current;
    params.set<std::vector<BoundaryName>>("boundary_names") = {"left", "right"};
    _app.getMeshGeneratorSystem().addMeshGenerator("BoundaryDeletionGenerator", step_name, params);
    _mg_names.push_back(step_name);
    current = step_name;
  }

  if (_second_order)
  {
    const std::string step_name = genSafeName(name(), "2nd_order");
    InputParameters params = _factory.getValidParams("ElementOrderConversionGenerator");
    params.set<MeshGeneratorName>("input") = current;
    params.set<MooseEnum>("conversion_type") = "SECOND_ORDER";
    _app.getMeshGeneratorSystem().addMeshGenerator(
        "ElementOrderConversionGenerator", step_name, params);
    _mg_names.push_back(step_name);
    current = step_name;
  }

  _top_mg_name = current;

  // Roll the heat structure about its axis (the x axis, along which it is generated) before it is
  // oriented
  if (const auto rotation = getParam<Real>("rotation"); rotation != 0.0)
  {
    const std::string step_name = genSafeName(name(), "rotation");
    InputParameters params = _factory.getValidParams("TransformGenerator");
    params.set<MeshGeneratorName>("input") = current;
    params.set<MooseEnum>("transform") = "ROTATE_WITH_MATRIX";
    params.set<RealTensorValue>("rotation_matrix") =
        DiscreteLineSegmentInterface::computeXRotationTransformationTensor(rotation);
    _app.getMeshGeneratorSystem().addMeshGenerator("TransformGenerator", step_name, params);
    _mg_names.push_back(step_name);
    current = step_name;
    _top_mg_name = current;
  }

  ComponentMeshTransformHelper::addMeshGenerators();
}

void
HeatStructure2DAC::addConstantDensitySolidPropertiesMaterial(const UserObjectName & sp_name,
                                                             Real T_ref,
                                                             const SubdomainName & block)
{
  const std::string class_name = "ADConstantDensityThermalSolidPropertiesMaterial";
  InputParameters params = _factory.getValidParams(class_name);
  params.set<std::vector<SubdomainName>>("block") = {block};
  params.set<std::vector<VariableName>>("temperature") = {"T_solid"};
  params.set<UserObjectName>("sp") = sp_name;
  params.set<Real>("T_ref") = T_ref;
  getProblem().addMaterial(class_name, genSafeName(name(), class_name, block), params);
}

void
HeatStructure2DAC::addMaterials()
{
  if (!isParamValid("solid_properties"))
    return;

  const auto sp_names = getParam<std::vector<UserObjectName>>("solid_properties");
  const auto T_ref = getParam<std::vector<Real>>("solid_properties_T_ref");
  for (unsigned int i = 0; i < sp_names.size(); i++)
    addConstantDensitySolidPropertiesMaterial(sp_names[i], T_ref[i], _blocks[i]);
}

void
HeatStructure2DAC::checkIntegrity()
{
  // The TRAP quadrature rule cannot integrate 2nd order elements
  if (_second_order)
    for (const auto * action : _awh.getActionListByName("setup_quadrature"))
      // Not every action on this task (e.g. THMSetupQuadratureAction) selects a quadrature type
      if (action->parameters().have_parameter<MooseEnum>("type") &&
          action->getParam<MooseEnum>("type") == "TRAP")
        mooseError(name(),
                   ": Cannot use TRAP quadrature rule with 2nd order elements.  Use SIMPSON or "
                   "GAUSS instead.");
}

std::vector<BoundaryName>
HeatStructure2DAC::buildExteriorBoundaries() const
{
  std::vector<BoundaryName> boundaries;
  for (const auto & side : {"inner", "outer", "start", "end"})
    boundaries.push_back(genName(name(), side));
  for (const auto & region_name : _region_names)
    for (const auto & side : {"start", "end"})
      boundaries.push_back(genName(name(), region_name, side));
  if (_has_axial_regions)
    for (const auto & axial_region_name : _axial_region_names)
      for (const auto & side : {"inner", "outer"})
        boundaries.push_back(genName(name(), axial_region_name, side));
  return boundaries;
}

bool
HeatStructure2DAC::hasBoundary(const BoundaryName & boundary) const
{
  if (hasExteriorBoundary(boundary))
    return true;
  for (const auto i : make_range(std::size_t(1), _region_names.size()))
    if (boundary == genName(name(), _region_names[i - 1], _region_names[i]))
      return true;
  if (_has_axial_regions)
    for (const auto & region_name : _region_names)
      for (const auto i : make_range(std::size_t(1), _axial_region_names.size()))
        if (boundary ==
            genName(name(), region_name, _axial_region_names[i - 1] + ":" + _axial_region_names[i]))
          return true;
  return false;
}

Real
HeatStructure2DAC::getBoundaryArea(const BoundaryName & boundary) const
{
  const Real total_width = totalWidth();
  if (boundary == genName(name(), "inner"))
    return computeRadialBoundaryArea(_length, 0.0);
  if (boundary == genName(name(), "outer"))
    return computeRadialBoundaryArea(_length, total_width);
  if (boundary == genName(name(), "start") || boundary == genName(name(), "end"))
    return computeAxialBoundaryArea(0.0, total_width);

  if (_has_axial_regions)
    for (const auto i : index_range(_axial_region_names))
    {
      if (boundary == genName(name(), _axial_region_names[i], "inner"))
        return computeRadialBoundaryArea(_lengths[i], 0.0);
      if (boundary == genName(name(), _axial_region_names[i], "outer"))
        return computeRadialBoundaryArea(_lengths[i], total_width);
    }

  Real y_min = 0.0;
  for (const auto j : index_range(_region_names))
  {
    const Real y_max = y_min + _widths[j];
    if (boundary == genName(name(), _region_names[j], "start") ||
        boundary == genName(name(), _region_names[j], "end"))
      return computeAxialBoundaryArea(y_min, y_max);
    if (j + 1 < _region_names.size() &&
        boundary == genName(name(), _region_names[j], _region_names[j + 1]))
      return computeRadialBoundaryArea(_length, y_max);
    if (_has_axial_regions)
      for (const auto i : make_range(std::size_t(1), _axial_region_names.size()))
        if (boundary == genName(name(),
                                _region_names[j],
                                _axial_region_names[i - 1] + ":" + _axial_region_names[i]))
          return computeAxialBoundaryArea(y_min, y_max);
    y_min = y_max;
  }
  mooseError(name(), ": '", boundary, "' is not a boundary of this heat structure.");
}

HeatStructure2DAC::ExteriorBoundaryType
HeatStructure2DAC::getExteriorBoundaryType(const BoundaryName & boundary) const
{
  if (boundary == genName(name(), "inner"))
    return ExteriorBoundaryType::INNER;
  if (boundary == genName(name(), "outer"))
    return ExteriorBoundaryType::OUTER;
  if (boundary == genName(name(), "start"))
    return ExteriorBoundaryType::START;
  if (boundary == genName(name(), "end"))
    return ExteriorBoundaryType::END;
  for (const auto & region_name : _region_names)
  {
    if (boundary == genName(name(), region_name, "start"))
      return ExteriorBoundaryType::START;
    if (boundary == genName(name(), region_name, "end"))
      return ExteriorBoundaryType::END;
  }
  if (_has_axial_regions)
    for (const auto & axial_region_name : _axial_region_names)
    {
      if (boundary == genName(name(), axial_region_name, "inner"))
        return ExteriorBoundaryType::INNER;
      if (boundary == genName(name(), axial_region_name, "outer"))
        return ExteriorBoundaryType::OUTER;
    }
  mooseError(name(), ": '", boundary, "' is not an exterior boundary of this heat structure.");
}

std::optional<ConvergenceName>
HeatStructure2DAC::nonlinearConvergenceName() const
{
  if (!isParamValid("solid_properties"))
    mooseError("ComponentsConvergence may only be used if 'solid_properties' is provided for '",
               name(),
               "'.");

  return ConvergenceName(genName(name(), "nlconv"));
}

void
HeatStructure2DAC::actOnAdditionalTasks()
{
  if (isParamValid("solid_properties") &&
      (_current_task == "add_functor_material" || _current_task == "add_postprocessor" ||
       _current_task == "add_convergence"))
    addConvergence();
}

void
HeatStructure2DAC::addConvergence()
{
  const auto & T_name = getPhysics().getParam<VariableName>("temperature_name");
  const auto sp_names = getParam<std::vector<UserObjectName>>("solid_properties");
  const auto T_ref = getParam<std::vector<Real>>("solid_properties_T_ref");
  const std::string step_property = genName(name(), "hs_T_step");

  if (_current_task == "add_functor_material")
  {
    // all regions share one functor material
    THM::addNonlinearStepFunctorMaterial(getProblem(),
                                         _factory,
                                         genName(name(), "hs_T_step_fmat"),
                                         _blocks,
                                         T_name,
                                         step_property,
                                         true);
  }
  else if (_current_task == "add_postprocessor")
  {
    for (const auto i : index_range(_blocks))
    {
      THM::addMaximumFunctorPostprocessor(
          getProblem(), _factory, step_property, _blocks[i] + "_T_step", T_ref[i], {_blocks[i]});

      {
        const std::string class_name = "AverageElementSize";
        InputParameters params = _factory.getValidParams(class_name);
        params.set<std::vector<SubdomainName>>("block") = {_blocks[i]};
        params.set<ExecFlagEnum>("execute_on") = EXEC_INITIAL;
        params.set<std::vector<OutputName>>("outputs") = {"none"};
        getProblem().addPostprocessor(class_name, _blocks[i] + "_havg", params);
      }
      {
        const std::string class_name = "NormalizedHeatStructureResidualNorm";
        InputParameters params = _factory.getValidParams(class_name);
        params.set<VariableName>("variable") = T_name;
        params.set<std::vector<SubdomainName>>("block") = {_blocks[i]};
        params.set<MooseEnum>("norm_type") = "l_inf";
        params.set<Real>("T_ref") = T_ref[i];
        params.set<UserObjectName>("solid_properties") = sp_names[i];
        params.set<PostprocessorName>("ref_elem_size") = _blocks[i] + "_havg";
        params.set<ExecFlagEnum>("execute_on") = EXEC_NONLINEAR_CONVERGENCE;
        params.set<std::vector<OutputName>>("outputs") = {"none"};
        getProblem().addPostprocessor(class_name, _blocks[i] + "_res", params);
      }
    }
  }
  else if (_current_task == "add_convergence")
  {
    std::vector<PostprocessorName> pp_names;
    std::vector<std::string> descriptions;
    std::vector<Real> tolerances;
    for (const auto & block : _blocks)
    {
      pp_names.push_back(block + "_T_step");
      descriptions.push_back("T step (" + block + ")");
      tolerances.push_back(getParam<Real>("T_rel_step_tol"));
    }
    for (const auto & block : _blocks)
    {
      pp_names.push_back(block + "_res");
      descriptions.push_back("residual (" + block + ")");
      tolerances.push_back(getParam<Real>("res_tol"));
    }
    THM::addMultiPostprocessorConvergence(
        getProblem(), _factory, *nonlinearConvergenceName(), pp_names, descriptions, tolerances);
  }
}
