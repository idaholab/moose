//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "IncompressiblePathAction.h"
#include "FEProblem.h"
#include "PhysicalConstants.h"

registerMooseAction("ThermalHydraulicsApp", IncompressiblePathAction, "add_variable");
registerMooseAction("ThermalHydraulicsApp", IncompressiblePathAction, "add_ic");
registerMooseAction("ThermalHydraulicsApp", IncompressiblePathAction, "add_scalar_kernel");
registerMooseAction("ThermalHydraulicsApp", IncompressiblePathAction, "add_functor_material");

InputParameters
IncompressiblePathAction::validParams()
{
  InputParameters params = Action::validParams();
  params.addClassDescription(
      "Adds the scalar variables, momentum and energy kernels, time derivatives and heat transfer "
      "coefficient functor materials of a path-integrated incompressible flow loop. The boundary "
      "closures must be provided by the user. Fluid temperature variables are named T<i>, with "
      "the first segment on T<segment_offset + 1>, so that T<segment_offset> and "
      "T<segment_offset + segment_count + 1> are the upstream and downstream end nodes.");

  params.addParam<bool>("operate_on_mass",
                        true,
                        "Whether the momentum kernel operates on the mass flow rate or, if false, "
                        "on the reference pressure drop with the mass flow rate coupled.");
  params.addParam<bool>(
      "is_implicit",
      true,
      "Whether an explicit (previous value calculation) or implicit (current value) is used");
  params.addRequiredParam<unsigned int>("segment_count", "Number of segments");
  params.addParam<unsigned int>(
      "segment_offset",
      0,
      "Number of nodes preceding this block's end node, to avoid renaming variables");

  params.addRequiredParam<UserObjectName>("fp", "The name of the user object for fluid properties");
  params.addRequiredParam<NonlinearVariableName>("mass_flow_rate",
                                                 "The name of the mass flow rate variable");
  params.addRequiredParam<NonlinearVariableName>(
      "reference_pressure_drop", "The name of the reference pressure drop variable");

  params.addParam<NonlinearVariableName>(
      "upstream_temperature",
      "Variable of the upstream end node, instead of T<segment_offset>. It is not created by this "
      "action, so that it can be shared with other blocks at a junction.");
  params.addParam<NonlinearVariableName>(
      "downstream_temperature",
      "Variable of the downstream end node, instead of T<segment_offset + segment_count + 1>. It "
      "is not created by this action, so that it can be shared with other blocks at a junction.");
  params.addParam<bool>("create_mass_flow_rate",
                        true,
                        "Whether to create the mass flow rate variable. Set to false if another "
                        "block or the user creates it.");
  params.addParam<bool>("create_pressure_drop",
                        true,
                        "Whether to create the reference pressure drop variable. Set to false if "
                        "another block or the user creates it, such as for blocks that share it.");
  params.addParam<std::vector<Real>>(
      "initial_temperatures",
      "Initial fluid temperatures [K] of the segment nodes, in flow order. The upstream and "
      "downstream end nodes, T<segment_offset> and T<segment_offset + segment_count + 1>, are "
      "created and included, as the first and last entry, unless 'upstream_temperature' and "
      "'downstream_temperature' name them, respectively");
  params.addParam<Real>("initial_mass_flow_rate",
                        "Initial mass flow rate [kg/s], required if 'create_mass_flow_rate'");
  params.addParam<Real>("initial_pressure_drop",
                        "Initial reference pressure drop [Pa], required if "
                        "'create_pressure_drop'");
  params.addParam<std::vector<Real>>(
      "initial_inner_wall_temperatures",
      "Initial inner wall temperature [K] of each segment, required if 'pipe_wall_CHT'");
  params.addParam<std::vector<Real>>(
      "initial_outer_wall_temperatures",
      "Initial outer wall temperature [K] of each segment, required if 'pipe_wall_CHT'");

  params.addParam<bool>(
      "pipe_wall_CHT",
      false,
      "Whether to model the pipe wall with an inner (Tw<i>) and an outer (Two<i>) "
      "temperature node per segment. Otherwise 'wall_temperatures' is used.");
  params.addParam<std::vector<NonlinearVariableName>>(
      "wall_temperatures",
      "Wall temperature variable of each segment, used if 'pipe_wall_CHT' is false");
  params.addParam<UserObjectName>("solid_properties",
                                  "The name of the user object for the wall solid properties");
  params.addParam<std::vector<MooseFunctorName>>(
      "inner_wall_areas", {}, "Cross-sectional area of the inner wall layer of each segment [m^2]");
  params.addParam<std::vector<MooseFunctorName>>(
      "outer_wall_areas", {}, "Cross-sectional area of the outer wall layer of each segment [m^2]");
  params.addParam<std::vector<MooseFunctorName>>(
      "interface_perimeters",
      {},
      "Perimeter of the interface between the inner and outer wall nodes of each segment [m]");
  params.addParam<std::vector<MooseFunctorName>>(
      "wall_thicknesses",
      {},
      "Radial conduction-path distance between the inner and outer wall nodes of each segment [m]");
  params.addParam<MooseEnum>("outer_wall_type",
                             MooseEnum("ambient heat_flux coupled_convective", "ambient"),
                             "Heat transfer boundary of the outer wall node: convection to an "
                             "ambient, a prescribed heat flux, or convection to a secondary fluid "
                             "loop");
  params.addParam<MooseFunctorName>("T_ambient", "Ambient temperature [K] (ambient)");
  params.addParam<MooseFunctorName>("htc_ambient",
                                    "Ambient heat transfer coefficient [W/(m^2-K)] (ambient)");
  params.addParam<std::vector<MooseFunctorName>>(
      "ambient_perimeters",
      {},
      "Outer perimeter of each segment exposed to the ambient [m] (ambient)");
  params.addParam<MooseFunctorName>(
      "emissivity",
      "Emissivity of the outer wall. If provided, radiation to 'T_ambient' is added (ambient)");
  params.addParam<MooseFunctorName>("heat_flux", "Heat flux on the outer wall [W/m^2] (heat_flux)");
  params.addParam<std::vector<MooseFunctorName>>(
      "heated_perimeters",
      {},
      "Outer perimeter of each segment over which the heat flux is applied [m] (heat_flux)");
  params.addParam<NonlinearVariableName>(
      "secondary_mass_flow_rate",
      "Mass flow rate variable of the secondary fluid (coupled_convective)");
  params.addParam<std::vector<NonlinearVariableName>>(
      "secondary_temperatures",
      "Secondary fluid temperature variables, one per node from T<segment_offset> to "
      "T<segment_offset + segment_count + 1>, so segment_count + 2 entries (coupled_convective)");
  params.addParam<std::vector<MooseFunctorName>>(
      "secondary_wetted_perimeters",
      {},
      "Wetted perimeter of the secondary flow of each segment [m] (coupled_convective)");
  params.addParam<std::vector<MooseFunctorName>>(
      "secondary_htcs",
      {},
      "Secondary fluid heat transfer coefficient functor of each segment [W/(m^2-K)] "
      "(coupled_convective)");

  params.addRequiredParam<MooseFunctorName>("reference_pressure", "System reference pressure [Pa]");
  params.addRequiredParam<std::vector<MooseFunctorName>>(
      "flow_areas", "Flow area of each segment [m^2]. Takes a vector of functors.");
  params.addRequiredParam<std::vector<MooseFunctorName>>(
      "wetted_perimeters", "Wetted perimeter of each segment [m]. Takes a vector of functors.");
  params.addRequiredParam<std::vector<MooseFunctorName>>(
      "lengths", "Length of each segment [m]. Takes a vector of functors.");
  params.addParam<std::vector<MooseFunctorName>>(
      "height_changes",
      {},
      "Height change from inlet to outlet of each segment [m]. Takes a vector of functors.");
  params.addParam<std::vector<MooseFunctorName>>(
      "forms_losses", {}, "Forms loss coefficient of each segment. Takes a vector of functors.");
  params.addParam<std::vector<MooseFunctorName>>(
      "pump_pressures", {}, "Pump pressure gain of each segment [Pa]. Takes a vector of functors.");
  params.addParam<std::vector<MooseFunctorName>>(
      "roughnesses", {}, "Wall roughness of each segment [m]. Takes a vector of functors.");
  params.addParam<MooseFunctorName>(
      "g", PhysicalConstants::acceleration_of_gravity, "Gravitational acceleration [m/s^2]");

  return params;
}

IncompressiblePathAction::IncompressiblePathAction(const InputParameters & params)
  : Action(params),
    _n_seg(getParam<unsigned int>("segment_count")),
    _offset(getParam<unsigned int>("segment_offset")),
    _cht(getParam<bool>("pipe_wall_CHT")),
    _mass_flow_rate(getParam<NonlinearVariableName>("mass_flow_rate")),
    _pressure_drop(getParam<NonlinearVariableName>("reference_pressure_drop"))
{
  for (const auto & pname : {"flow_areas", "wetted_perimeters", "lengths"})
    if (getParam<std::vector<MooseFunctorName>>(pname).size() != _n_seg)
      paramError(pname, "Must have one entry per segment (", _n_seg, ")");
  for (const auto & pname : {"height_changes", "forms_losses", "pump_pressures", "roughnesses"})
  {
    const auto size = getParam<std::vector<MooseFunctorName>>(pname).size();
    if (size != 0 && size != _n_seg)
      paramError(pname, "Must be empty or have one entry per segment (", _n_seg, ")");
  }

  if (!isParamValid("initial_temperatures"))
    paramError("initial_temperatures", "Required to create the temperature variables");
  // The segment nodes, and the end nodes that this block creates
  const auto n_temps = _n_seg + createsUpstreamNode() + createsDownstreamNode();
  if (getParam<std::vector<Real>>("initial_temperatures").size() != n_temps)
    paramError("initial_temperatures",
               "Must have ",
               n_temps,
               " entries: segment_count, plus one for each end node that is created (the upstream "
               "and downstream end nodes are created unless 'upstream_temperature' and "
               "'downstream_temperature' are given, respectively)");
  if (getParam<bool>("create_mass_flow_rate") && !isParamValid("initial_mass_flow_rate"))
    paramError("initial_mass_flow_rate", "Required if 'create_mass_flow_rate' is true");
  if (getParam<bool>("create_pressure_drop") && !isParamValid("initial_pressure_drop"))
    paramError("initial_pressure_drop", "Required if 'create_pressure_drop' is true");
  if (_cht)
    for (const auto & pname :
         {"initial_inner_wall_temperatures", "initial_outer_wall_temperatures"})
    {
      if (!isParamValid(pname))
        paramError(pname, "Required if 'pipe_wall_CHT' is true");
      if (getParam<std::vector<Real>>(pname).size() != _n_seg)
        paramError(pname, "Must have one entry per segment (", _n_seg, ")");
    }

  if (!_cht)
  {
    if (!isParamValid("wall_temperatures"))
      paramError("wall_temperatures", "Required if 'pipe_wall_CHT' is false");
    if (getParam<std::vector<NonlinearVariableName>>("wall_temperatures").size() != _n_seg)
      paramError("wall_temperatures", "Must have one entry per segment (", _n_seg, ")");
    return;
  }

  if (!isParamValid("solid_properties"))
    paramError("solid_properties", "Required if 'pipe_wall_CHT' is true");
  std::vector<std::string> wall_vectors = {
      "inner_wall_areas", "outer_wall_areas", "interface_perimeters", "wall_thicknesses"};
  const auto & type = getParam<MooseEnum>("outer_wall_type");
  if (type == "ambient")
  {
    wall_vectors.push_back("ambient_perimeters");
    for (const auto & pname : {"T_ambient", "htc_ambient"})
      if (!isParamValid(pname))
        paramError(pname, "Required if 'outer_wall_type' is ambient");
  }
  else if (type == "heat_flux")
  {
    wall_vectors.push_back("heated_perimeters");
    if (!isParamValid("heat_flux"))
      paramError("heat_flux", "Required if 'outer_wall_type' is heat_flux");
  }
  else
  {
    wall_vectors.push_back("secondary_wetted_perimeters");
    wall_vectors.push_back("secondary_htcs");
    for (const auto & pname : {"secondary_mass_flow_rate", "secondary_temperatures"})
      if (!isParamValid(pname))
        paramError(pname, "Required if 'outer_wall_type' is coupled_convective");
    if (getParam<std::vector<NonlinearVariableName>>("secondary_temperatures").size() != _n_seg + 2)
      paramError("secondary_temperatures", "Must have segment_count + 2 entries");
  }
  for (const auto & pname : wall_vectors)
    if (getParam<std::vector<MooseFunctorName>>(pname).size() != _n_seg)
      paramError(pname, "Must have one entry per segment (", _n_seg, ")");
}

std::string
IncompressiblePathAction::temperatureName(const unsigned int node) const
{
  return "T" + Moose::stringify(node);
}

std::string
IncompressiblePathAction::nodeName(const unsigned int k) const
{
  if (k == 0 && isParamValid("upstream_temperature"))
    return getParam<NonlinearVariableName>("upstream_temperature");
  if (k == _n_seg + 1 && isParamValid("downstream_temperature"))
    return getParam<NonlinearVariableName>("downstream_temperature");
  return temperatureName(_offset + k);
}

std::string
IncompressiblePathAction::htcName(const unsigned int segment) const
{
  return name() + "_htc" + Moose::stringify(segment);
}

std::string
IncompressiblePathAction::spacingName(const unsigned int segment) const
{
  return name() + "_spacing" + Moose::stringify(segment);
}

bool
IncompressiblePathAction::createsUpstreamNode() const
{
  return !isParamValid("upstream_temperature");
}

bool
IncompressiblePathAction::createsDownstreamNode() const
{
  return !isParamValid("downstream_temperature");
}

std::vector<std::pair<std::string, Real>>
IncompressiblePathAction::variableValues() const
{
  std::vector<std::pair<std::string, Real>> values;
  const auto & temperatures = getParam<std::vector<Real>>("initial_temperatures");

  // The entries run over the nodes from the upstream to the downstream end node, leaving out the
  // end nodes that this block does not create
  unsigned int entry = 0;
  if (createsUpstreamNode())
    values.emplace_back(temperatureName(_offset), temperatures[entry++]);
  for (const auto i : make_range(1u, _n_seg + 1))
    values.emplace_back(temperatureName(_offset + i), temperatures[entry++]);
  if (createsDownstreamNode())
    values.emplace_back(temperatureName(_offset + _n_seg + 1), temperatures[entry++]);

  if (getParam<bool>("create_mass_flow_rate"))
    values.emplace_back(_mass_flow_rate, getParam<Real>("initial_mass_flow_rate"));
  if (getParam<bool>("create_pressure_drop"))
    values.emplace_back(_pressure_drop, getParam<Real>("initial_pressure_drop"));

  if (_cht)
    for (const auto k : make_range(_n_seg))
    {
      values.emplace_back("Tw" + Moose::stringify(_offset + k + 1),
                          getParam<std::vector<Real>>("initial_inner_wall_temperatures")[k]);
      values.emplace_back("Two" + Moose::stringify(_offset + k + 1),
                          getParam<std::vector<Real>>("initial_outer_wall_temperatures")[k]);
    }
  return values;
}

void
IncompressiblePathAction::addVariables()
{
  for (const auto & [var, _] : variableValues())
  {
    auto params = _factory.getValidParams("MooseVariableScalar");
    params.set<MooseEnum>("family") = "SCALAR";
    params.set<MooseEnum>("order") = "FIRST";
    _problem->addVariable("MooseVariableScalar", var, params);
  }
}

void
IncompressiblePathAction::addInitialConditions()
{
  // Each task runs on its own action object, so the list is rebuilt instead of stored
  for (const auto & [var, value] : variableValues())
  {
    auto params = _factory.getValidParams("ScalarConstantIC");
    params.set<VariableName>("variable") = var;
    params.set<Real>("value") = value;
    _problem->addInitialCondition("ScalarConstantIC", name() + "_" + var + "_ic", params);
  }
}

void
IncompressiblePathAction::act()
{
  if (_current_task == "add_variable")
    addVariables();
  else if (_current_task == "add_ic")
    addInitialConditions();
  else if (_current_task == "add_scalar_kernel")
    addScalarKernels();
  else if (_current_task == "add_functor_material")
    addFunctorMaterials();
}

void
IncompressiblePathAction::addScalarKernels()
{
  const auto fp = getParam<UserObjectName>("fp");

  // Momentum kernel, which sees the temperatures of all segments
  std::vector<VariableName> temperatures;
  for (const auto i : make_range(1u, _n_seg + 1))
    temperatures.push_back(temperatureName(_offset + i));

  const bool on_mass = getParam<bool>("operate_on_mass");
  const std::string mom_type = on_mass ? "ADIncompressibleMomentumSPScalarKernel"
                                       : "ADCoupledPressureIncompressibleMomentumSPScalarKernel";
  auto mom_params = _factory.getValidParams(mom_type);
  mom_params.set<NonlinearVariableName>("variable") = on_mass ? _mass_flow_rate : _pressure_drop;
  if (on_mass)
    mom_params.set<std::vector<VariableName>>("reference_pressure_drop") = {
        VariableName(_pressure_drop)};
  else
    mom_params.set<std::vector<VariableName>>("coupled_mass_flow_rate") = {
        VariableName(_mass_flow_rate)};
  mom_params.set<std::vector<VariableName>>("temperatures") = temperatures;
  mom_params.set<std::vector<UserObjectName>>("fp") = {fp};
  mom_params.set<MooseFunctorName>("reference_pressure") =
      getParam<MooseFunctorName>("reference_pressure");
  mom_params.set<bool>("is_implicit") = getParam<bool>("is_implicit");
  mom_params.set<MooseFunctorName>("g") = getParam<MooseFunctorName>("g");
  mom_params.set<std::vector<MooseFunctorName>>("areas") =
      getParam<std::vector<MooseFunctorName>>("flow_areas");
  mom_params.set<std::vector<MooseFunctorName>>("perimeters") =
      getParam<std::vector<MooseFunctorName>>("wetted_perimeters");
  mom_params.set<std::vector<MooseFunctorName>>("lengths") =
      getParam<std::vector<MooseFunctorName>>("lengths");
  // The kernel needs every vector at full length, so an omitted one means zero in each segment
  for (const auto & pname : {"height_changes", "forms_losses", "pump_pressures", "roughnesses"})
  {
    auto values = getParam<std::vector<MooseFunctorName>>(pname);
    if (values.empty())
      values.assign(_n_seg, "0");
    mom_params.set<std::vector<MooseFunctorName>>(pname) = values;
  }
  _problem->addScalarKernel(mom_type, name() + "_momentum", mom_params);

  if (on_mass)
  {
    auto dt_params = _factory.getValidParams("ADScalarTimeDerivative");
    dt_params.set<NonlinearVariableName>("variable") = _mass_flow_rate;
    _problem->addScalarKernel("ADScalarTimeDerivative", name() + "_momentum_dt", dt_params);
  }
  else
  {
    // The pressure drop is the unknown, so its inertia is the time derivative of the coupled flow
    auto dt_params = _factory.getValidParams("CoupledODETimeDerivative");
    dt_params.set<NonlinearVariableName>("variable") = _pressure_drop;
    dt_params.set<std::vector<VariableName>>("v") = {VariableName(_mass_flow_rate)};
    _problem->addScalarKernel("CoupledODETimeDerivative", name() + "_momentum_dt", dt_params);
  }

  // One energy kernel and time derivative per segment
  const auto & areas = getParam<std::vector<MooseFunctorName>>("flow_areas");
  const auto & perimeters = getParam<std::vector<MooseFunctorName>>("wetted_perimeters");
  const auto & lengths = getParam<std::vector<MooseFunctorName>>("lengths");
  for (const auto i : make_range(1u, _n_seg + 1))
  {
    const auto T = temperatureName(_offset + i);

    auto params = _factory.getValidParams("ADIncompressibleEnergySPScalarKernel");
    params.set<NonlinearVariableName>("variable") = T;
    params.set<UserObjectName>("fp") = fp;
    params.set<MooseFunctorName>("reference_pressure") =
        getParam<MooseFunctorName>("reference_pressure");
    params.set<bool>("is_implicit") = getParam<bool>("is_implicit");
    params.set<std::vector<VariableName>>("mass_flow_rate") = {VariableName(_mass_flow_rate)};
    params.set<std::vector<VariableName>>("inlet_temperature") = {VariableName(nodeName(i - 1))};
    params.set<std::vector<VariableName>>("outlet_temperature") = {VariableName(nodeName(i + 1))};
    params.set<std::vector<VariableName>>("wall_temperature") = {
        VariableName(_cht ? std::string("Tw" + Moose::stringify(_offset + i))
                          : std::string(getParam<std::vector<NonlinearVariableName>>(
                                "wall_temperatures")[i - 1]))};
    params.set<MooseFunctorName>("area") = areas[i - 1];
    params.set<MooseFunctorName>("perimeter") = perimeters[i - 1];
    params.set<MooseFunctorName>("length") = lengths[i - 1];
    params.set<MooseFunctorName>("heat_transfer_coefficient") = htcName(i);
    // Matches the segment-averaged wall heat transfer of the verification inputs
    params.set<bool>("use_fluid_node_temp") = false;
    _problem->addScalarKernel(
        "ADIncompressibleEnergySPScalarKernel", name() + "_energy" + Moose::stringify(i), params);

    auto dt_params = _factory.getValidParams("ADScalarTimeDerivative");
    dt_params.set<NonlinearVariableName>("variable") = T;
    _problem->addScalarKernel(
        "ADScalarTimeDerivative", name() + "_energy_dt" + Moose::stringify(i), dt_params);
  }

  if (_cht)
    addWallKernels();
}

void
IncompressiblePathAction::addWallKernels()
{
  const auto & lengths = getParam<std::vector<MooseFunctorName>>("lengths");
  const auto & perimeters = getParam<std::vector<MooseFunctorName>>("wetted_perimeters");
  const auto & inner_areas = getParam<std::vector<MooseFunctorName>>("inner_wall_areas");
  const auto & outer_areas = getParam<std::vector<MooseFunctorName>>("outer_wall_areas");
  const auto type = getParam<MooseEnum>("outer_wall_type");
  const auto solid = getParam<UserObjectName>("solid_properties");
  const bool implicit = getParam<bool>("is_implicit");

  const auto var = [](const std::string & name) { return std::vector<VariableName>{name}; };
  const auto inner = [this](const unsigned int i) { return "Tw" + Moose::stringify(_offset + i); };
  const auto outer = [this](const unsigned int i) { return "Two" + Moose::stringify(_offset + i); };

  for (const auto i : make_range(1u, _n_seg + 1))
  {
    // The end nodes of the wall are their own neighbors, so no axial conduction leaves the chain
    const auto up = i == 1 ? i : i - 1;
    const auto down = i == _n_seg ? i : i + 1;
    const MooseFunctorName up_spacing =
        i == 1 ? lengths[i - 1] : MooseFunctorName(spacingName(i - 1));
    const MooseFunctorName down_spacing =
        i == _n_seg ? lengths[i - 1] : MooseFunctorName(spacingName(i));
    const auto idx = Moose::stringify(i);

    // Parameters shared by the inner and outer wall nodes
    const auto common = [&](InputParameters & params,
                            const std::vector<MooseFunctorName> & areas,
                            const std::function<std::string(unsigned int)> & node)
    {
      params.set<std::vector<VariableName>>("upstream_wall_temperature") = var(node(up));
      params.set<std::vector<VariableName>>("downstream_wall_temperature") = var(node(down));
      params.set<UserObjectName>("solid_properties") = solid;
      params.set<MooseFunctorName>("area") = areas[i - 1];
      params.set<MooseFunctorName>("interface_perimeter") =
          getParam<std::vector<MooseFunctorName>>("interface_perimeters")[i - 1];
      params.set<MooseFunctorName>("wall_thickness") =
          getParam<std::vector<MooseFunctorName>>("wall_thicknesses")[i - 1];
      params.set<MooseFunctorName>("length") = lengths[i - 1];
      params.set<MooseFunctorName>("upstream_spacing") = up_spacing;
      params.set<MooseFunctorName>("downstream_spacing") = down_spacing;
      params.set<MooseFunctorName>("upstream_area") = areas[up - 1];
      params.set<MooseFunctorName>("downstream_area") = areas[down - 1];
      params.set<bool>("is_implicit") = implicit;
    };

    // Inner wall node, exchanging heat with the fluid
    auto in_params = _factory.getValidParams("ADPipeInnerWallTemperatureScalarKernel");
    in_params.set<NonlinearVariableName>("variable") = inner(i);
    common(in_params, inner_areas, inner);
    in_params.set<std::vector<VariableName>>("mass_flow_rate") = var(_mass_flow_rate);
    in_params.set<std::vector<VariableName>>("outer_wall_temperature") = var(outer(i));
    in_params.set<std::vector<VariableName>>("fluid_temperature") =
        var(temperatureName(_offset + i));
    in_params.set<std::vector<VariableName>>("upstream_fluid_temperature") = var(nodeName(i - 1));
    in_params.set<std::vector<VariableName>>("downstream_fluid_temperature") = var(nodeName(i + 1));
    in_params.set<MooseFunctorName>("wetted_perimeter") = perimeters[i - 1];
    in_params.set<MooseFunctorName>("heat_transfer_coefficient") = htcName(i);
    // Must match the energy kernel so the wall and the fluid exchange the same heat
    in_params.set<bool>("use_fluid_node_temp") = false;
    _problem->addScalarKernel(
        "ADPipeInnerWallTemperatureScalarKernel", name() + "_inner_wall" + idx, in_params);

    // Outer wall node, with the selected boundary
    const std::string out_type = type == "ambient" ? "ADPipeOuterWallAmbientTemperatureScalarKernel"
                                 : type == "heat_flux"
                                     ? "ADPipeOuterWallHeatFluxScalarKernel"
                                     : "ADPipeOuterWallCoupledConvectiveTemperatureScalarKernel";
    auto out_params = _factory.getValidParams(out_type);
    out_params.set<NonlinearVariableName>("variable") = outer(i);
    common(out_params, outer_areas, outer);
    out_params.set<std::vector<VariableName>>("inner_wall_temperature") = var(inner(i));
    if (type == "ambient")
    {
      out_params.set<MooseFunctorName>("T_ambient") = getParam<MooseFunctorName>("T_ambient");
      out_params.set<MooseFunctorName>("htc_ambient") = getParam<MooseFunctorName>("htc_ambient");
      out_params.set<MooseFunctorName>("ambient_perimeter") =
          getParam<std::vector<MooseFunctorName>>("ambient_perimeters")[i - 1];
    }
    else if (type == "heat_flux")
    {
      out_params.set<MooseFunctorName>("heat_flux") = getParam<MooseFunctorName>("heat_flux");
      out_params.set<MooseFunctorName>("heated_perimeter") =
          getParam<std::vector<MooseFunctorName>>("heated_perimeters")[i - 1];
    }
    else
    {
      const auto & Ts = getParam<std::vector<NonlinearVariableName>>("secondary_temperatures");
      out_params.set<std::vector<VariableName>>("mass_flow_rate") =
          var(getParam<NonlinearVariableName>("secondary_mass_flow_rate"));
      // Ts holds the nodes from T<offset> to T<offset + segment_count + 1>
      out_params.set<std::vector<VariableName>>("fluid_temperature") = var(Ts[i]);
      out_params.set<std::vector<VariableName>>("upstream_fluid_temperature") = var(Ts[i - 1]);
      out_params.set<std::vector<VariableName>>("downstream_fluid_temperature") = var(Ts[i + 1]);
      out_params.set<MooseFunctorName>("wetted_perimeter") =
          getParam<std::vector<MooseFunctorName>>("secondary_wetted_perimeters")[i - 1];
      out_params.set<MooseFunctorName>("heat_transfer_coefficient") =
          getParam<std::vector<MooseFunctorName>>("secondary_htcs")[i - 1];
      out_params.set<bool>("use_fluid_node_temp") = false;
    }
    _problem->addScalarKernel(out_type, name() + "_outer_wall" + idx, out_params);

    // Radiation is added on top of the ambient convection
    if (type == "ambient" && isParamValid("emissivity"))
    {
      auto rad_params = _factory.getValidParams("ADPipeOuterWallRadiationScalarKernel");
      rad_params.set<NonlinearVariableName>("variable") = outer(i);
      rad_params.set<UserObjectName>("solid_properties") = solid;
      rad_params.set<MooseFunctorName>("area") = outer_areas[i - 1];
      rad_params.set<MooseFunctorName>("perimeter") =
          getParam<std::vector<MooseFunctorName>>("ambient_perimeters")[i - 1];
      rad_params.set<MooseFunctorName>("T_ambient") = getParam<MooseFunctorName>("T_ambient");
      rad_params.set<MooseFunctorName>("emissivity") = getParam<MooseFunctorName>("emissivity");
      rad_params.set<bool>("is_implicit") = implicit;
      _problem->addScalarKernel("ADPipeOuterWallRadiationScalarKernel",
                                name() + "_outer_wall_radiation" + idx,
                                rad_params);
    }

    // Wall time derivatives
    for (const auto & wall : {inner(i), outer(i)})
    {
      auto dt_params = _factory.getValidParams("ADScalarTimeDerivative");
      dt_params.set<NonlinearVariableName>("variable") = wall;
      _problem->addScalarKernel("ADScalarTimeDerivative", name() + "_" + wall + "_dt", dt_params);
    }
  }
}

void
IncompressiblePathAction::addFunctorMaterials()
{
  const auto & areas = getParam<std::vector<MooseFunctorName>>("flow_areas");
  const auto & perimeters = getParam<std::vector<MooseFunctorName>>("wetted_perimeters");

  for (const auto i : make_range(1u, _n_seg + 1))
  {
    auto params = _factory.getValidParams("ADDittusBoelterHTCFunctorMaterial");
    params.set<std::vector<VariableName>>("mass_flow_rate") = {VariableName(_mass_flow_rate)};
    params.set<std::vector<VariableName>>("T_fluid") = {VariableName(temperatureName(_offset + i))};
    params.set<std::vector<VariableName>>("T_fluid_inlet") = {VariableName(nodeName(i - 1))};
    params.set<std::vector<VariableName>>("T_fluid_outlet") = {VariableName(nodeName(i + 1))};
    params.set<UserObjectName>("fluid_properties") = getParam<UserObjectName>("fp");
    params.set<MooseFunctorName>("reference_pressure") =
        getParam<MooseFunctorName>("reference_pressure");
    params.set<MooseFunctorName>("flow_area") = areas[i - 1];
    params.set<MooseFunctorName>("wetted_perimeter") = perimeters[i - 1];
    _problem->addFunctorMaterial("ADDittusBoelterHTCFunctorMaterial", htcName(i), params);
  }

  // Axial distance between the wall nodes of adjacent segments, the mean of the two lengths
  if (_cht)
  {
    const auto & lengths = getParam<std::vector<MooseFunctorName>>("lengths");
    for (const auto i : make_range(1u, _n_seg))
    {
      auto params = _factory.getValidParams("ADParsedFunctorMaterial");
      params.set<std::string>("property_name") = spacingName(i);
      params.set<std::vector<std::string>>("functor_names") = {lengths[i - 1], lengths[i]};
      params.set<std::vector<std::string>>("functor_symbols") = {"L_up", "L_down"};
      params.set<std::string>("expression") = "(L_up + L_down) / 2";
      _problem->addFunctorMaterial("ADParsedFunctorMaterial", spacingName(i), params);
    }
  }
}
