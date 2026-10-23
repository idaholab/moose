//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "FlowChannel1PhaseAC.h"
#include "SlopeReconstruction1DInterface.h"
#include "FlowBoundary1PhaseAC.h"
#include "THMUtils.h"
#include "FlowChannel1PhasePhysics.h"
#include "ActionFactory.h"

// Registered under the classic Component's name ('FlowChannel1Phase') rather than this class's own
// name, so an input file can move a flow channel from [Components] to [ActionComponents] without
// also renaming 'type'. The C++ class itself keeps its 'AC' suffix to stay distinguishable from
// the classic FlowChannel1Phase Component in the source code.
registerMooseActionAliased("ThermalHydraulicsApp",
                           FlowChannel1PhaseAC,
                           "FlowChannel1Phase",
                           "add_mesh_generator");
// FlowChannel1PhaseAC creates and attaches its own FlowChannel1PhasePhysics; see the constructor
registerMooseActionAliased("ThermalHydraulicsApp",
                           FlowChannel1PhaseAC,
                           "FlowChannel1Phase",
                           "init_component_physics");
registerActionComponentAliased("ThermalHydraulicsApp", FlowChannel1PhaseAC, "FlowChannel1Phase");

InputParameters
FlowChannel1PhaseAC::validParams()
{
  InputParameters params = ActionComponent::validParams();
  params += ComponentMeshTransformHelper::validParams();
  params += FlowChannel1PhasePhysics::sharedComponentParams();
  params.addClassDescription(
      "A 1D single-phase flow channel, with its mesh generated through the MeshGenerator system.");

  params.addParam<bool>("name_multiple_ht_by_index",
                        true,
                        "If true, when there are multiple heat transfer components connected to "
                        "this flow channel, use their index for naming related quantities; "
                        "otherwise, use the name of the heat transfer component.");
  params.addRequiredRangeCheckedParam<Real>("length", "length > 0", "Length of the flow channel");
  params.addRequiredRangeCheckedParam<unsigned int>(
      "n_elems", "n_elems > 0", "Number of elements along the flow channel");

  // Use THM's classic naming for the flow channel's orientation, instead of
  // ComponentMeshTransformHelper's generic 'direction'. InputParameters::renameParam() redirects
  // ComponentMeshTransformHelper's internal queryParam("direction") calls to the 'orientation'
  // value, so no change is needed in the mixin itself.
  params.renameParam("direction",
                     "orientation",
                     "Direction to orient the flow channel with, assuming it is initially "
                     "oriented along the X-axis (1, 0, 0).");

  return params;
}

FlowChannel1PhaseAC::FlowChannel1PhaseAC(const InputParameters & params)
  : ActionComponent(params),
    ComponentMeshTransformHelper(params),
    GravityInterface(params),
    _length(getParam<Real>("length")),
    _n_elems(getParam<unsigned int>("n_elems")),
    _physics(nullptr)
{
  THM::informExperimental(*this);
  _dimension = 1;
  // ComponentMeshTransformHelper adds its own required task
  addRequiredTask("add_mesh_generator");
  addRequiredTask("init_component_physics");

  // Build and register the physics defining this flow channel's governing equations, mirroring
  // how AddActionComponentAction itself builds this component - so the user does not need to
  // declare a separate [Physics] block (see class documentation).
  const std::string physics_type = "FlowChannel1PhasePhysics";
  InputParameters physics_params = _action_factory.getValidParams(physics_type);
  physics_params.blockFullpath() = params.blockFullpath();
  physics_params.set<bool>("_built_by_moose") = true;
  physics_params.set<std::string>("registered_identifier") = "(AutoBuilt)";

  physics_params.set<UserObjectName>("fp") = getParam<UserObjectName>("fp");
  physics_params.set<FunctionName>("A") = getParam<FunctionName>("A");
  physics_params.set<FunctionName>("initial_p") = getParam<FunctionName>("initial_p");
  physics_params.set<FunctionName>("initial_T") = getParam<FunctionName>("initial_T");
  physics_params.set<FunctionName>("initial_vel") = getParam<FunctionName>("initial_vel");
  physics_params.set<std::vector<Real>>("scaling_factor_1phase") =
      getParam<std::vector<Real>>("scaling_factor_1phase");
  physics_params.set<RealVectorValue>("gravity_vector") = _gravity_vector;
  physics_params.set<std::vector<std::string>>("closures") =
      getParam<std::vector<std::string>>("closures");
  if (isParamValid("f"))
    physics_params.set<FunctionName>("f") = getParam<FunctionName>("f");
  if (isParamValid("D_h"))
    physics_params.set<FunctionName>("D_h") = getParam<FunctionName>("D_h");
  physics_params.set<Real>("roughness") = getParam<Real>("roughness");
  physics_params.set<Real>("PoD") = getParam<Real>("PoD");
  physics_params.set<bool>("name_multiple_ht_by_index") =
      getParam<bool>("name_multiple_ht_by_index");
  physics_params.set<MooseEnum>("rdg_slope_reconstruction") =
      getParam<MooseEnum>("rdg_slope_reconstruction");

  auto physics_action = _action_factory.create(physics_type, name() + "_physics", physics_params);
  _physics = dynamic_cast<FlowChannel1PhasePhysics *>(physics_action.get());
  if (!_physics)
    mooseError("Internal error: failed to create this component's FlowChannel1PhasePhysics");
  _awh.addActionBlock(physics_action);
}

void
FlowChannel1PhaseAC::addMeshGenerators()
{
  InputParameters params = _factory.getValidParams("GeneratedMeshGenerator");
  params.set<MooseEnum>("dim") = "1";
  params.set<Real>("xmax") = _length;
  params.set<unsigned int>("nx") = _n_elems;
  params.set<std::string>("boundary_name_prefix") = name();
  params.set<SubdomainName>("subdomain_name") = name();
  _app.getMeshGeneratorSystem().addMeshGenerator(
      "GeneratedMeshGenerator", name() + "_base", params);
  _mg_names.push_back(name() + "_base");
  _blocks.push_back(name());

  // Rename the generated boundaries to match THM's <name>:in / <name>:out convention, used by
  // classic THM Components (Component1D) for inlet/outlet/junction boundary references.
  InputParameters rename_params = _factory.getValidParams("RenameBoundaryGenerator");
  rename_params.set<MeshGeneratorName>("input") = _mg_names.back();
  rename_params.set<std::vector<BoundaryName>>("old_boundary") = {name() + "_left",
                                                                  name() + "_right"};
  rename_params.set<std::vector<BoundaryName>>("new_boundary") = {name() + ":in", name() + ":out"};
  _app.getMeshGeneratorSystem().addMeshGenerator(
      "RenameBoundaryGenerator", name() + "_renamed", rename_params);
  _mg_names.push_back(name() + "_renamed");

  addShapeMeshGenerators();

  // Classic THM boundary components create a sideset named after themselves at the end of the flow
  // channel they connect to, which inputs use to refer to the boundary (e.g. in postprocessors that
  // look up the boundary's UserObject by this name). Create the same sidesets for the boundary
  // components attached to this flow channel.
  for (const auto * boundary : _awh.getActions<FlowBoundary1PhaseAC>())
    if (boundary->connectedComponentName() == name())
    {
      const std::string step_name = name() + "_" + boundary->name() + "_sideset";
      InputParameters sideset_params = _factory.getValidParams("ParsedGenerateSideset");
      sideset_params.set<MeshGeneratorName>("input") = _mg_names.back();
      sideset_params.set<std::vector<BoundaryName>>("included_boundaries") = {boundary->input()};
      sideset_params.set<std::string>("combinatorial_geometry") = "1";
      sideset_params.set<BoundaryName>("new_sideset_name") = boundary->name();
      _app.getMeshGeneratorSystem().addMeshGenerator(
          "ParsedGenerateSideset", step_name, sideset_params);
      _mg_names.push_back(step_name);
    }

  // Add a nodeset with all the nodes of the flow channel, named after the component as in classic
  // THM's Component1D. Heat transfer components use it to transfer values onto the flow channel.
  InputParameters nodeset_params = _factory.getValidParams("ParsedGenerateNodeset");
  nodeset_params.set<MeshGeneratorName>("input") = _mg_names.back();
  nodeset_params.set<BoundaryName>("new_nodeset_name") = name();
  nodeset_params.set<std::vector<SubdomainName>>("included_subdomains") = {name()};
  nodeset_params.set<std::string>("expression") = "1";
  // The expression does not depend on the distribution of the mesh
  nodeset_params.set<bool>("allow_distributed_meshes") = true;
  _app.getMeshGeneratorSystem().addMeshGenerator(
      "ParsedGenerateNodeset", name() + "_nodeset", nodeset_params);
  _mg_names.push_back(name() + "_nodeset");

  _top_mg_name = _mg_names.back();

  ComponentMeshTransformHelper::addMeshGenerators();
}

void
FlowChannel1PhaseAC::addPhysics()
{
  _physics->addComponent(*this);
}

const FlowChannel1PhasePhysics &
FlowChannel1PhaseAC::getPhysics() const
{
  mooseAssert(_physics, "The physics has not been created yet");
  return *_physics;
}
