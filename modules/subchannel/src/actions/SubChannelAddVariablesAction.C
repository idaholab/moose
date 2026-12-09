//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SubChannelAddVariablesAction.h"
#include "ActionWarehouse.h"
#include "ActionFactory.h"
#include "AddAuxVariableAction.h"
#include "FEProblemBase.h"
#include "SubChannelApp.h"
#include "AddMeshGeneratorAction.h"
#include "MooseUtils.h"
#include "SubChannelMesh.h"

registerMooseAction("SubChannelApp", SubChannelAddVariablesAction, "add_aux_variable");

InputParameters
SubChannelAddVariablesAction::validParams()
{
  InputParameters params = Action::validParams();
  params.addClassDescription("Adds the variables associated with the subchannel problem");
  params.addParam<bool>("full_output", false, "Add optional subchannel output variables");
  return params;
}

SubChannelAddVariablesAction::SubChannelAddVariablesAction(const InputParameters & parameters)
  : Action(parameters),
    _fe_family(AddAuxVariableAction::getAuxVariableFamilies()),
    _fe_order(AddAuxVariableAction::getAuxVariableOrders())
{
}

void
SubChannelAddVariablesAction::addAuxVariable(const std::string & var_name,
                                             const std::vector<SubdomainName> & blocks)
{
  const auto & aux_actions = _awh.getActions<AddAuxVariableAction>();

  for (const auto * aux_action : aux_actions)
    if (aux_action->name() == var_name)
      return;

  auto params = _factory.getValidParams("MooseVariable");
  params.set<MooseEnum>("family") = _fe_family;
  params.set<MooseEnum>("order") = _fe_order;
  params.set<std::vector<SubdomainName>>("block") = blocks;

  _problem->addAuxVariable("MooseVariable", var_name, params);
}

bool
SubChannelAddVariablesAction::isAssemblyBlock(const SubdomainName & name,
                                              const SubdomainName & block,
                                              const unsigned int n_assemblies)
{
  if (name == block)
    return true;
  // An SCM core mesh generator names the blocks of assembly k <block>_k
  const auto prefix = block + "_";
  if (name.size() <= prefix.size() || name.compare(0, prefix.size(), prefix) != 0)
    return false;
  const auto suffix = name.substr(prefix.size());
  // A suffix longer than the largest assembly index would also overflow the conversion
  if (!MooseUtils::isDigits(suffix) || suffix.size() > std::to_string(n_assemblies).size())
    return false;
  return std::stoul(suffix) < n_assemblies;
}

std::vector<SubdomainName>
SubChannelAddVariablesAction::meshBlocks(const std::vector<SubdomainName> & blocks) const
{
  const auto n_assemblies = dynamic_cast<const SubChannelMesh &>(*_mesh).getNumAssemblies();
  std::vector<SubdomainName> mesh_blocks;
  for (const auto id : _mesh->meshSubdomains())
  {
    const auto & name = _mesh->getSubdomainName(id);
    for (const auto & block : blocks)
      if (isAssemblyBlock(name, block, n_assemblies))
        mesh_blocks.push_back(name);
  }
  return mesh_blocks;
}

void
SubChannelAddVariablesAction::act()
{
  bool pin_mesh_exist = false;
  bool duct_mesh_exist = false;

  std::vector<SubdomainName> fluid_blocks;
  std::vector<SubdomainName> pin_blocks;
  std::vector<SubdomainName> duct_blocks;

  const auto & mesh_actions = _awh.getActions<AddMeshGeneratorAction>();

  for (const auto * mesh_action : mesh_actions)
  {
    if (!mesh_action->parameters().isParamValid("type"))
      continue;

    const auto & generator_type = mesh_action->getParam<std::string>("type");

    if (generator_type == "SCMQuadAssemblyMeshGenerator")
    {
      fluid_blocks = {"subchannel"};
      const auto & mesh_generator_params = mesh_action->getObjectParams();
      const auto nx = mesh_generator_params.get<unsigned int>("nx");
      const auto ny = mesh_generator_params.get<unsigned int>("ny");
      if (nx > 1 && ny > 1)
      {
        pin_mesh_exist = true;
        pin_blocks = {"fuel_pins"};
      }
    }
    else if (generator_type == "SCMTriAssemblyMeshGenerator")
    {
      fluid_blocks = {"subchannel"};
      pin_mesh_exist = true;
      pin_blocks = {"fuel_pins"};
    }
    else if (generator_type == "SCMQuadSubChannelMeshGenerator" ||
             generator_type == "SCMTriSubChannelMeshGenerator")
    {
      // Use the user-provided mesh generator block name
      fluid_blocks = {mesh_action->name()};
    }

    if (generator_type == "SCMTriPinMeshGenerator" || generator_type == "SCMQuadPinMeshGenerator")
    {
      pin_mesh_exist = true;
      // Use the user-provided mesh generator block name
      pin_blocks = {mesh_action->name()};
    }

    if (generator_type == "SCMTriDuctMeshGenerator" || generator_type == "SCMQuadDuctMeshGenerator")
    {
      duct_mesh_exist = true;
      // Use the user-provided mesh generator block name; a core may have several duct generators
      duct_blocks.push_back(mesh_action->name());
    }
  }

  // Backward-compatible fallback if no explicit subchannel mesh generator name was found
  if (fluid_blocks.empty())
    fluid_blocks = {"subchannel"};

  fluid_blocks = meshBlocks(fluid_blocks);
  pin_blocks = meshBlocks(pin_blocks);
  duct_blocks = meshBlocks(duct_blocks);

  std::vector<std::pair<std::string, std::vector<SubdomainName>>> vars_to_add;

  // Always-fluid variables
  vars_to_add.push_back({SubChannelApp::MASS_FLOW_RATE, fluid_blocks});
  vars_to_add.push_back({SubChannelApp::SURFACE_AREA, fluid_blocks});
  vars_to_add.push_back({SubChannelApp::SUM_CROSSFLOW, fluid_blocks});
  vars_to_add.push_back({SubChannelApp::PRESSURE, fluid_blocks});
  vars_to_add.push_back({SubChannelApp::WETTED_PERIMETER, fluid_blocks});
  vars_to_add.push_back({SubChannelApp::ENTHALPY, fluid_blocks});
  vars_to_add.push_back({SubChannelApp::TEMPERATURE, fluid_blocks});
  vars_to_add.push_back({SubChannelApp::DENSITY, fluid_blocks});
  vars_to_add.push_back({SubChannelApp::VISCOSITY, fluid_blocks});
  vars_to_add.push_back({SubChannelApp::DISPLACEMENT, fluid_blocks});

  // q_prime lives on pins if pins exist, otherwise on the fluid mesh
  if (pin_mesh_exist)
    vars_to_add.push_back({SubChannelApp::LINEAR_HEAT_RATE, pin_blocks});
  else
    vars_to_add.push_back({SubChannelApp::LINEAR_HEAT_RATE, fluid_blocks});

  // Pin-only variables
  if (pin_mesh_exist)
  {
    vars_to_add.push_back({SubChannelApp::PIN_TEMPERATURE, pin_blocks});
    vars_to_add.push_back({SubChannelApp::PIN_DIAMETER, pin_blocks});
    // HTC is a subchannel-average output stored on the fluid mesh.
    vars_to_add.push_back({SubChannelApp::HEAT_TRANSFER_COEFFICIENT, fluid_blocks});
  }

  // Duct-only variables
  if (duct_mesh_exist)
  {
    vars_to_add.push_back({SubChannelApp::DUCT_HEAT_FLUX, duct_blocks});
    vars_to_add.push_back({SubChannelApp::DUCT_TEMPERATURE, duct_blocks});
  }

  if (getParam<bool>("full_output"))
  {
    vars_to_add.push_back({SubChannelApp::PRESSURE_DROP, fluid_blocks});
    vars_to_add.push_back({SubChannelApp::FRICTION_FACTOR, fluid_blocks});
  }

  for (const auto & var_info : vars_to_add)
    addAuxVariable(var_info.first, var_info.second);
}
