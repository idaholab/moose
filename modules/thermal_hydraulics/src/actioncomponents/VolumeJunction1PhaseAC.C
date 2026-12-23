//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "VolumeJunction1PhaseAC.h"

#include <sstream>
#include "FlowChannel1PhaseAC.h"
#include "THMNames.h"
#include "THMUtils.h"
#include "Numerics.h"
#include "PhysicsVariableCoordinator.h"
#include "AugmentSparsityBetweenElements.h"
#include "MooseUtils.h"
#include "MooseApp.h"
#include "MooseMesh.h"

// Registered under the classic Component's name ('VolumeJunction1Phase') rather than this class's
// own name; see FlowChannel1PhaseAC.C for why.
registerMooseActionAliased("ThermalHydraulicsApp",
                           VolumeJunction1PhaseAC,
                           "VolumeJunction1Phase",
                           "add_mesh_generator");
registerMooseActionAliased("ThermalHydraulicsApp",
                           VolumeJunction1PhaseAC,
                           "VolumeJunction1Phase",
                           "add_variable");
registerMooseActionAliased("ThermalHydraulicsApp",
                           VolumeJunction1PhaseAC,
                           "VolumeJunction1Phase",
                           "add_aux_variable");
registerMooseActionAliased("ThermalHydraulicsApp",
                           VolumeJunction1PhaseAC,
                           "VolumeJunction1Phase",
                           "add_ic");
registerMooseActionAliased("ThermalHydraulicsApp",
                           VolumeJunction1PhaseAC,
                           "VolumeJunction1Phase",
                           "add_user_object");
registerMooseActionAliased("ThermalHydraulicsApp",
                           VolumeJunction1PhaseAC,
                           "VolumeJunction1Phase",
                           "add_bc");
registerMooseActionAliased("ThermalHydraulicsApp",
                           VolumeJunction1PhaseAC,
                           "VolumeJunction1Phase",
                           "add_kernel");
registerMooseActionAliased("ThermalHydraulicsApp",
                           VolumeJunction1PhaseAC,
                           "VolumeJunction1Phase",
                           "add_aux_kernel");
registerMooseActionAliased("ThermalHydraulicsApp",
                           VolumeJunction1PhaseAC,
                           "VolumeJunction1Phase",
                           "add_material");
registerActionComponentAliased("ThermalHydraulicsApp",
                               VolumeJunction1PhaseAC,
                               "VolumeJunction1Phase");

const unsigned int VolumeJunction1PhaseAC::N_EQ = 5;

InputParameters
VolumeJunction1PhaseAC::validParams()
{
  InputParameters params = ActionComponent::validParams();
  params += GravityInterface::validParams();

  params.addParam<std::vector<BoundaryName>>(
      "connections",
      "The flow channel boundaries to connect, each in the form 'component_name:in' or "
      "'component_name:out'");

  params.addRequiredParam<Real>("volume", "Volume of the junction [m^3]");
  params.addRequiredParam<Point>("position", "Spatial position of the center of the junction [m]");

  params.addParam<FunctionName>("initial_p", "Initial pressure [Pa]");
  params.addParam<FunctionName>("initial_T", "Initial temperature [K]");
  params.addParam<FunctionName>("initial_vel_x", "Initial velocity in x-direction [m/s]");
  params.addParam<FunctionName>("initial_vel_y", "Initial velocity in y-direction [m/s]");
  params.addParam<FunctionName>("initial_vel_z", "Initial velocity in z-direction [m/s]");

  params.addParam<Real>("scaling_factor_rhoV", 1.0, "Scaling factor for rho*V [-]");
  params.addParam<Real>("scaling_factor_rhouV", 1.0, "Scaling factor for rho*u*V [-]");
  params.addParam<Real>("scaling_factor_rhovV", 1.0, "Scaling factor for rho*v*V [-]");
  params.addParam<Real>("scaling_factor_rhowV", 1.0, "Scaling factor for rho*w*V [-]");
  params.addParam<Real>("scaling_factor_rhoEV", 1.0, "Scaling factor for rho*E*V [-]");

  params.addParam<Real>("K", 0., "Form loss factor [-]");
  params.addParam<Real>("A_ref", 0., "Reference area [m^2]");
  params.declareControllable("K");

  params.addParam<bool>("apply_velocity_scaling",
                        false,
                        "Set to true to apply the scaling to the normal velocity. See "
                        "documentation for more information.");

  params.addParam<bool>("use_hydrostatic_correction",
                        false,
                        "Set to true to use the slope reconstruction of the flow channel "
                        "solution at the junction faces, with the junction as the missing "
                        "neighbor, and to move the junction solution hydrostatically to the "
                        "faces, so that a fluid at rest stays at rest under gravity. This is an "
                        "experimental feature. See documentation for more information.");

  params.addClassDescription(
      "Junction with a non-zero volume connecting an arbitrary number of flow channels for "
      "1-phase flow.");

  return params;
}

VolumeJunction1PhaseAC::VolumeJunction1PhaseAC(const InputParameters & params)
  : ActionComponent(params),
    GravityInterface(params),
    _connections(isParamValid("connections") ? getParam<std::vector<BoundaryName>>("connections")
                                             : std::vector<BoundaryName>()),
    _volume(getParam<Real>("volume")),
    _position(getParam<Point>("position")),
    _scaling_factor_rhoV(getParam<Real>("scaling_factor_rhoV")),
    _scaling_factor_rhouV(getParam<Real>("scaling_factor_rhouV")),
    _scaling_factor_rhovV(getParam<Real>("scaling_factor_rhovV")),
    _scaling_factor_rhowV(getParam<Real>("scaling_factor_rhowV")),
    _scaling_factor_rhoEV(getParam<Real>("scaling_factor_rhoEV")),
    _K(getParam<Real>("K")),
    _A_ref(getParam<Real>("A_ref")),
    _apply_velocity_scaling(getParam<bool>("apply_velocity_scaling")),
    _use_hydrostatic_correction(getParam<bool>("use_hydrostatic_correction")),
    _junction_uo_name(genName(name(), "junction_uo")),
    _rm_added(false),
    _rhoV_var_name("rhoV"),
    _rhouV_var_name("rhouV"),
    _rhovV_var_name("rhovV"),
    _rhowV_var_name("rhowV"),
    _rhoEV_var_name("rhoEV"),
    _pressure_var_name("p"),
    _temperature_var_name("T"),
    _velocity_var_name("vel")
{
  THM::informExperimental(*this);

  // Note: 'A_ref' can be required by derived classes
  if (!params.isParamRequired("A_ref") && params.isParamSetByUser("A_ref") &&
      !params.isParamSetByUser("K"))
    mooseWarning("Parameter 'A_ref' is specified, but 'K' is not specified, so the junction will "
                 "behave as if there were no form loss.");

  // The initial conditions are all required, but are checked here to list the missing ones, as
  // classic VolumeJunction1Phase does
  {
    const std::vector<std::string> ic_params{
        "initial_p", "initial_T", "initial_vel_x", "initial_vel_y", "initial_vel_z"};
    std::ostringstream oss;
    for (const auto & ic_param : ic_params)
      if (!isParamValid(ic_param))
        oss << " " << ic_param;
    if (!oss.str().empty() && !_app.isRestarting())
      paramError("initial_p", "The following initial condition parameters are missing:", oss.str());
  }

  if (_use_hydrostatic_correction && processor_id() == 0)
    mooseInfo("The hydrostatic correction of the volume junctions ('use_hydrostatic_correction') "
              "is an experimental feature.");

  _dimension = 0;
  _blocks = {name()};

  // A derived class that does not take 'connections' sets them up itself
  if (isParamValid("connections") || params.isParamRequired("connections"))
    setupConnections();

  addRequiredTask("add_mesh_generator");
  addRequiredTask("add_variable");
  addRequiredTask("add_aux_variable");
  addRequiredTask("add_ic");
  addRequiredTask("add_user_object");
  addRequiredTask("add_bc");
  addRequiredTask("add_kernel");
  addRequiredTask("add_aux_kernel");
  addRequiredTask("add_material");
}

RealVectorValue
VolumeJunction1PhaseAC::connectedDirection(unsigned int i) const
{
  const auto & fch = THM::getComponent<FlowChannel1PhaseAC>(
      _awh, *this, "connections", _connected_component_names[i], "FlowChannel1Phase");
  return fch.isParamValid("orientation") ? fch.direction() : RealVectorValue(1, 0, 0);
}

void
VolumeJunction1PhaseAC::setupConnections()
{
  if (_connections.size() == 0)
    paramError("connections", "There must be at least one connection.");

  _connected_component_names.clear();
  _normals.clear();
  for (const auto & connection : _connections)
  {
    _connected_component_names.push_back(THM::parseConnectedComponentName(connection));
    _normals.push_back(THM::parseConnectionNormal(connection));
  }
}

const FlowChannel1PhasePhysics &
VolumeJunction1PhaseAC::connectedPhysics(unsigned int i) const
{
  return THM::getComponent<FlowChannel1PhaseAC>(
             _awh, *this, "connections", _connected_component_names[i], "FlowChannel1Phase")
      .getPhysics();
}

UserObjectName
VolumeJunction1PhaseAC::fluidPropertiesName() const
{
  const UserObjectName fp_name = connectedPhysics(0).fluidPropertiesName();
  for (unsigned int i = 1; i < _connected_component_names.size(); i++)
    if (connectedPhysics(i).fluidPropertiesName() != fp_name)
      mooseError(name(), ": All connected flow channels must use the same fluid properties.");
  return fp_name;
}

std::vector<UserObjectName>
VolumeJunction1PhaseAC::dependsOnUserObjects() const
{
  std::vector<UserObjectName> deps;
  for (unsigned int i = 0; i < _connected_component_names.size(); i++)
    deps.push_back(connectedPhysics(i).numericalFluxUserObjectName());
  return deps;
}

void
VolumeJunction1PhaseAC::addMeshGenerators()
{
  const std::string class_name = "ElementGenerator";
  InputParameters params = _factory.getValidParams(class_name);
  params.set<std::vector<Point>>("nodal_positions") = {_position};
  params.set<std::vector<dof_id_type>>("element_connectivity") = {0};
  params.set<MooseEnum>("elem_type") = "NODEELEM";
  params.set<SubdomainName>("subdomain_name") = name();
  _app.getMeshGeneratorSystem().addMeshGenerator(class_name, name() + "_base", params);
  _mg_names.push_back(name() + "_base");
  _top_mg_name = _mg_names.back();
}

void
VolumeJunction1PhaseAC::addSolverVariables()
{
  const std::vector<VariableName> var_names = {
      _rhoV_var_name, _rhouV_var_name, _rhovV_var_name, _rhowV_var_name, _rhoEV_var_name};
  const std::vector<Real> scaling_factors = {_scaling_factor_rhoV,
                                             _scaling_factor_rhouV,
                                             _scaling_factor_rhovV,
                                             _scaling_factor_rhowV,
                                             _scaling_factor_rhoEV};
  for (unsigned int i = 0; i < N_EQ; i++)
    requestJunctionVariable(true, var_names[i], scaling_factors[i]);
}

void
VolumeJunction1PhaseAC::requestJunctionVariable(const bool nl,
                                                const VariableName & var_name,
                                                const Real scaling_factor)
{
  const std::string var_type = "MooseVariable";
  InputParameters params = _factory.getValidParams(var_type);
  params.set<MooseEnum>("family") = "MONOMIAL";
  params.set<MooseEnum>("order") = "CONSTANT";
  if (nl)
    params.set<std::vector<Real>>("scaling") = {scaling_factor};
  PhysicsVariableCoordinator::findOrCreate(_awh, _action_factory)
      .requestVariable(nl, var_type, var_name, params, _blocks, name());
}

void
VolumeJunction1PhaseAC::addAuxiliaryVariables()
{
  for (const auto & var_name : {_pressure_var_name, _temperature_var_name, _velocity_var_name})
    requestJunctionVariable(false, var_name, 1.0);
}

void
VolumeJunction1PhaseAC::addVolumeJunctionIC(const VariableName & var_name,
                                            const std::string & quantity)
{
  const std::string class_name = "VolumeJunction1PhaseIC";
  InputParameters params = _factory.getValidParams(class_name);
  params.set<std::vector<SubdomainName>>("block") = _blocks;
  params.set<VariableName>("variable") = var_name;
  params.set<MooseEnum>("quantity") = quantity;
  params.applySpecificParameters(parameters(),
                                 {"initial_p",
                                  "initial_T",
                                  "initial_vel_x",
                                  "initial_vel_y",
                                  "initial_vel_z",
                                  "volume",
                                  "position"});
  params.set<UserObjectName>("fluid_properties") = fluidPropertiesName();
  getProblem().addInitialCondition(class_name, genName(name(), var_name, "ic"), params);
}

void
VolumeJunction1PhaseAC::addInitialConditions()
{
  addVolumeJunctionIC(_rhoV_var_name, "rhoV");
  addVolumeJunctionIC(_rhouV_var_name, "rhouV");
  addVolumeJunctionIC(_rhovV_var_name, "rhovV");
  addVolumeJunctionIC(_rhowV_var_name, "rhowV");
  addVolumeJunctionIC(_rhoEV_var_name, "rhoEV");

  addVolumeJunctionIC(_pressure_var_name, "p");
  addVolumeJunctionIC(_temperature_var_name, "T");
  addVolumeJunctionIC(_velocity_var_name, "vel");
}

void
VolumeJunction1PhaseAC::addUserObjects()
{
  for (const auto i : index_range(_connected_component_names))
    if (!connectedPhysics(i).passiveTransportSolutionVariableNames().empty())
      paramError("connections", "This Component type does not support passive transport.");

  auto & mesh = getProblem().mesh();
  const subdomain_id_type junction_subdomain_id = mesh.getSubdomainID(name());

  // Build the element-adjacency map for AugmentSparsityBetweenElements now that the mesh exists:
  // the junction's own NodeElem needs coupling to every connected flow channel's end element (but
  // those end elements do not need coupling to each other - see the class documentation).
  {
    dof_id_type junction_elem_id = libMesh::DofObject::invalid_id;
    for (const auto & elem : mesh.getMesh().active_element_ptr_range())
      if (elem->subdomain_id() == junction_subdomain_id)
      {
        junction_elem_id = elem->id();
        break;
      }
    // With a distributed mesh, only some ranks see the element; all ranks need the same id
    comm().min(junction_elem_id);
    if (junction_elem_id == libMesh::DofObject::invalid_id)
      mooseError(name(), ": could not find the junction's own NodeElem in the mesh.");

    for (const auto & connected : THM::findConnectedElements(mesh, _connections, *this))
    {
      _elem_map[junction_elem_id].push_back(connected._elem_id);
      _elem_map[connected._elem_id].push_back(junction_elem_id);
      _processor_ids.push_back(connected._processor_id);

      // With the hydrostatic correction, the slope reconstruction at the junction faces also uses
      // the neighbors of the end elements, so they are coupled to the junction as well
      if (_use_hydrostatic_correction &&
          connected._neighbor_elem_id != libMesh::DofObject::invalid_id)
      {
        _elem_map[junction_elem_id].push_back(connected._neighbor_elem_id);
        _elem_map[connected._neighbor_elem_id].push_back(junction_elem_id);
      }
    }
  }

  buildVolumeJunctionUserObject();
}

ExecFlagEnum
VolumeJunction1PhaseAC::junctionUserObjectExecFlags()
{
  ExecFlagEnum execute_on(MooseUtils::getDefaultExecFlagEnum());
  execute_on = {EXEC_INITIAL, EXEC_LINEAR, EXEC_NONLINEAR};
  return execute_on;
}

subdomain_id_type
VolumeJunction1PhaseAC::junctionSubdomainID() const
{
  return _awh.getMesh()->getSubdomainID(name());
}

InputParameters
VolumeJunction1PhaseAC::junctionUserObjectParameters(const std::string & class_name) const
{
  std::vector<UserObjectName> numerical_flux_names;
  for (unsigned int i = 0; i < _connected_component_names.size(); i++)
    numerical_flux_names.push_back(connectedPhysics(i).numericalFluxUserObjectName());

  InputParameters params = _factory.getValidParams(class_name);
  params.set<bool>("use_scalar_variables") = false;
  params.set<subdomain_id_type>("junction_subdomain_id") = junctionSubdomainID();
  params.set<std::vector<BoundaryName>>("boundary") = _connections;
  params.set<std::vector<Real>>("normals") = _normals;
  params.set<std::vector<processor_id_type>>("processor_ids") = _processor_ids;
  params.set<std::vector<UserObjectName>>("numerical_flux_names") = numerical_flux_names;
  params.set<Real>("volume") = _volume;
  params.set<std::vector<VariableName>>("A") = {THM::AREA};
  params.set<std::vector<VariableName>>("A_linear") = {THM::AREA_LINEAR};
  params.set<std::vector<VariableName>>("rhoA") = {THM::RHOA};
  params.set<std::vector<VariableName>>("rhouA") = {THM::RHOUA};
  params.set<std::vector<VariableName>>("rhoEA") = {THM::RHOEA};
  params.set<std::vector<VariableName>>("rhoV") = {_rhoV_var_name};
  params.set<std::vector<VariableName>>("rhouV") = {_rhouV_var_name};
  params.set<std::vector<VariableName>>("rhovV") = {_rhovV_var_name};
  params.set<std::vector<VariableName>>("rhowV") = {_rhowV_var_name};
  params.set<std::vector<VariableName>>("rhoEV") = {_rhoEV_var_name};
  params.set<Real>("K") = _K;
  params.set<Real>("A_ref") = _A_ref;
  params.set<UserObjectName>("fp") = fluidPropertiesName();
  params.set<ExecFlagEnum>("execute_on") = junctionUserObjectExecFlags();
  return params;
}

void
VolumeJunction1PhaseAC::setHydrostaticCorrectionParameters(InputParameters & params) const
{
  params.set<bool>("use_hydrostatic_correction") = _use_hydrostatic_correction;
  if (!_use_hydrostatic_correction)
    return;

  // The hydrostatic correction uses the slope reconstruction scheme and gravity of the connected
  // flow channels, so all of them must have the same ones
  const auto scheme = connectedPhysics(0).getParam<MooseEnum>("rdg_slope_reconstruction");
  for (const auto i : index_range(_connected_component_names))
  {
    const auto & physics = connectedPhysics(i);
    if (!physics.getParam<MooseEnum>("rdg_slope_reconstruction").compareCurrent(scheme))
      paramError("use_hydrostatic_correction",
                 "The hydrostatic correction requires the same 'rdg_slope_reconstruction' in all "
                 "connected flow channels, but '",
                 _connected_component_names[i],
                 "' has a different one.");
    if (!THM::absoluteFuzzyEqualVectors(physics.getParam<RealVectorValue>("gravity_vector"),
                                        _gravity_vector))
      paramError("use_hydrostatic_correction",
                 "The hydrostatic correction requires the same 'gravity_vector' in all connected "
                 "flow channels, but '",
                 _connected_component_names[i],
                 "' has a different one.");
  }

  params.set<MooseEnum>("scheme") = scheme;
  params.set<RealVectorValue>("gravity_vector") = _gravity_vector;
  params.set<Point>("position") = _position;
}

void
VolumeJunction1PhaseAC::buildVolumeJunctionUserObject()
{
  const std::string class_name = "ADVolumeJunction1PhaseUserObject";
  InputParameters params = junctionUserObjectParameters(class_name);
  setHydrostaticCorrectionParameters(params);
  params.set<bool>("apply_velocity_scaling") = _apply_velocity_scaling;
  getProblem().addUserObject(class_name, _junction_uo_name, params);
  THM::connectComponentControllableParam(*this, "K", class_name, _junction_uo_name);
}

void
VolumeJunction1PhaseAC::addWeakBCs()
{
  for (std::size_t i = 0; i < _connections.size(); i++)
    for (const auto & var : {THM::RHOA, THM::RHOUA, THM::RHOEA})
    {
      const std::string class_name = "ADVolumeJunction1PhaseBC";
      InputParameters params = _factory.getValidParams(class_name);
      params.set<std::vector<BoundaryName>>("boundary") = {_connections[i]};
      params.set<Real>("normal") = _normals[i];
      params.set<NonlinearVariableName>("variable") = var;
      params.set<UserObjectName>("volume_junction_uo") = _junction_uo_name;
      params.set<unsigned int>("connection_index") = i;
      params.set<std::vector<VariableName>>("rhoA") = {THM::RHOA};
      params.set<std::vector<VariableName>>("rhouA") = {THM::RHOUA};
      params.set<std::vector<VariableName>>("rhoEA") = {THM::RHOEA};
      params.set<bool>("implicit") = THM::implicitTimeIntegrationFlag(_app);
      getProblem().addBoundaryCondition(
          class_name, genName(name(), i, var + ":volume_junction_bc"), params);
    }
}

void
VolumeJunction1PhaseAC::addKernels()
{
  const std::vector<VariableName> var_names = {
      _rhoV_var_name, _rhouV_var_name, _rhovV_var_name, _rhowV_var_name, _rhoEV_var_name};
  for (unsigned int i = 0; i < N_EQ; i++)
  {
    {
      const std::string class_name = "ADTimeDerivative";
      InputParameters params = _factory.getValidParams(class_name);
      params.set<NonlinearVariableName>("variable") = var_names[i];
      params.set<std::vector<SubdomainName>>("block") = _blocks;
      getProblem().addKernel(class_name, genName(name(), var_names[i], "td"), params);
    }
    {
      const std::string class_name = "ADVolumeJunctionAdvectionKernel";
      InputParameters params = _factory.getValidParams(class_name);
      params.set<NonlinearVariableName>("variable") = var_names[i];
      params.set<UserObjectName>("volume_junction_uo") = _junction_uo_name;
      params.set<unsigned int>("equation_index") = i;
      params.set<std::vector<SubdomainName>>("block") = _blocks;
      getProblem().addKernel(class_name, genName(name(), var_names[i], "vja"), params);
    }
  }
}

void
VolumeJunction1PhaseAC::addAuxiliaryKernels()
{
  const std::vector<std::pair<std::string, VariableName>> quantities = {
      {"pressure", _pressure_var_name},
      {"temperature", _temperature_var_name},
      {"speed", _velocity_var_name}};
  for (const auto & quantity_and_name : quantities)
  {
    const std::string class_name = "VolumeJunction1PhaseAux";
    InputParameters params = _factory.getValidParams(class_name);
    params.set<AuxVariableName>("variable") = quantity_and_name.second;
    params.set<MooseEnum>("quantity") = quantity_and_name.first;
    params.set<Real>("volume") = _volume;
    params.set<std::vector<VariableName>>("rhoV") = {_rhoV_var_name};
    params.set<std::vector<VariableName>>("rhouV") = {_rhouV_var_name};
    params.set<std::vector<VariableName>>("rhovV") = {_rhovV_var_name};
    params.set<std::vector<VariableName>>("rhowV") = {_rhowV_var_name};
    params.set<std::vector<VariableName>>("rhoEV") = {_rhoEV_var_name};
    params.set<UserObjectName>("fp") = fluidPropertiesName();
    params.set<std::vector<SubdomainName>>("block") = _blocks;
    getProblem().addAuxKernel(class_name, genName(name(), quantity_and_name.first, "aux"), params);
  }
}

void
VolumeJunction1PhaseAC::addMaterials()
{
  // An error message results if there is any block without a material, so until this restriction
  // is removed, we must add a dummy material that computes no material properties.
  const std::string class_name = "GenericConstantMaterial";
  InputParameters params = _factory.getValidParams(class_name);
  params.set<std::vector<SubdomainName>>("block") = _blocks;
  params.set<std::vector<std::string>>("prop_names") = {};
  params.set<std::vector<Real>>("prop_values") = {};
  getProblem().addMaterial(class_name, genName(name(), "dummy_mat"), params);
}

void
VolumeJunction1PhaseAC::actOnAdditionalTasks()
{
  if (_current_task == "add_aux_variable")
    addAuxiliaryVariables();
  else if (_current_task == "add_ic")
    addInitialConditions();
  else if (_current_task == "add_bc")
    addWeakBCs();
  else if (_current_task == "add_kernel")
    addKernels();
  else if (_current_task == "add_aux_kernel")
    addAuxiliaryKernels();
}

void
VolumeJunction1PhaseAC::addRelationshipManagers(Moose::RelationshipManagerType when_type)
{
  // This virtual is called once per RelationshipManagerType category (geometric, algebraic,
  // coupling); add the (single) RM only once, on the first call. _elem_map is populated later, in
  // addUserObjects() - the RM holds a reference to it, consulted only once mesh distribution
  // actually needs it, well after the mesh (and thus _elem_map) exist.
  if (_rm_added || when_type != Moose::RelationshipManagerType::GEOMETRIC)
    return;
  _rm_added = true;

  const std::string class_name = "AugmentSparsityBetweenElements";
  InputParameters params = _factory.getValidParams(class_name);
  params.set<Moose::RelationshipManagerType>("rm_type") =
      Moose::RelationshipManagerType::COUPLING | Moose::RelationshipManagerType::ALGEBRAIC |
      Moose::RelationshipManagerType::GEOMETRIC;
  params.set<std::string>("for_whom") = name();
  params.set<MooseMesh *>("mesh") = _awh.getMesh().get();
  params.set<std::map<dof_id_type, std::vector<dof_id_type>> *>("_elem_map") = &_elem_map;
  auto rm =
      _factory.create<RelationshipManager>(class_name, genName(name(), "sparsity_rm"), params);
  if (!_app.addRelationshipManager(rm))
    _factory.releaseSharedObjects(*rm);
}
