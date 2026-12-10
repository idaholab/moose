//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SCMSolutionTransfer.h"
#include "MultiApp.h"
#include "FEProblemBase.h"
#include "DisplacedProblem.h"
#include "SubChannelMesh.h"
#include "SubChannelAddVariablesAction.h"

namespace
{
bool
isDeprecatedPinTransferType(const InputParameters & parameters)
{
  const auto & type = parameters.getObjectType();
  return type == "SCMPinSolutionTransfer" || type == "PinSolutionTransfer";
}
}

registerMooseObject("SubChannelApp", SCMSolutionTransfer);
registerMooseObjectRenamed("SubChannelApp",
                           SolutionTransfer,
                           "06/30/2027 24:00",
                           SCMSolutionTransfer);
registerMooseObjectRenamed("SubChannelApp",
                           SCMPinSolutionTransfer,
                           "06/30/2027 24:00",
                           SCMSolutionTransfer);
registerMooseObjectRenamed("SubChannelApp",
                           PinSolutionTransfer,
                           "06/30/2027 24:00",
                           SCMSolutionTransfer);

InputParameters
SCMSolutionTransfer::validParams()
{
  InputParameters params = MultiAppTransfer::validParams();
  params.addRequiredParam<std::vector<AuxVariableName>>("variable",
                                                        "The auxiliary variables to transfer.");
  MooseEnum transfer_type("subchannel pin", "subchannel");
  params.addParam<MooseEnum>("transfer_type",
                             transfer_type,
                             "Whether to transfer subchannel-centered or pin-centered fields.");
  params.addClassDescription(
      "Transfers subchannel or pin solutions from a SubChannel mesh onto a visualization mesh.");
  return params;
}

SCMSolutionTransfer::SCMSolutionTransfer(const InputParameters & parameters)
  : MultiAppTransfer(parameters),
    _var_names(getParam<std::vector<AuxVariableName>>("variable")),
    _pin_transfer(
        getParam<MooseEnum>("transfer_type") == "pin" ||
        (!parameters.isParamSetByUser("transfer_type") && isDeprecatedPinTransferType(parameters)))
{
  if (_directions.contains(Transfer::FROM_MULTIAPP))
    paramError("from_multiapp", "This transfer works only into multi-app.");
}

void
SCMSolutionTransfer::initialSetup()
{
  MultiAppTransfer::initialSetup();
  for (const auto var_index : index_range(_var_names))
  {
    if (_to_problems.empty())
      continue;

    MooseVariableFieldBase & from_var = _subproblem.getVariable(
        0, _var_names[var_index], Moose::VarKindType::VAR_ANY, Moose::VarFieldType::VAR_FIELD_ANY);
    const auto & fe_type = from_var.feType();

    if (fe_type.family != LAGRANGE || fe_type.order != FIRST)
      paramError("variable",
                 "This transfer requires a first order Lagrange variable for the source variable");

    MooseVariableFieldBase & to_var = _to_problems[0]->getVariable(
        0, _var_names[var_index], Moose::VarKindType::VAR_ANY, Moose::VarFieldType::VAR_FIELD_ANY);
    const auto & fe_type_target = to_var.feType();

    if (fe_type_target.family != LAGRANGE || fe_type_target.order != FIRST)
      paramError("variable",
                 "This transfer requires a first order Lagrange variable for the source variable");
  }
}

void
SCMSolutionTransfer::execute()
{
  TIME_SECTION(
      "MultiAppDetailedSolutionBaseTransfer::execute()", 5, "Transferring subchannel solutions");
  getAppInfo();

  switch (_current_direction)
  {
    case TO_MULTIAPP:
    case BETWEEN_MULTIAPP:
      transferToMultiApps();
      break;

    default:
      break;
  }
}

void
SCMSolutionTransfer::transferToMultiApps()
{
  mooseAssert(_from_meshes.size() == 1, "Only one source mesh can be active in this transfer.");
  auto * from_mesh = dynamic_cast<SubChannelMesh *>(_from_meshes[0]);
  if (from_mesh == nullptr)
    mooseError("This transfer works only with SubChannelMesh classes.");
  if (_pin_transfer && !from_mesh->pinMeshExist())
    mooseError(
        "This transfer was configured for pin variables, but the source mesh has no pin mesh.");

  // Every rank takes part in the transfer to every app, since gathering the source values is
  // collective on this app's communicator, whether or not the rank holds part of the target app
  for (const auto i : make_range(getToMultiApp()->numGlobalApps()))
    transferVarsToApp(i);
}

void
SCMSolutionTransfer::transferVarsToApp(unsigned int app_idx)
{
  transferNodalVars(app_idx);
}

void
SCMSolutionTransfer::transferNodalVars(unsigned int app_idx)
{
  const SubChannelMesh & from_mesh = dynamic_cast<SubChannelMesh &>(*_from_meshes[0]);
  FEProblemBase & from_problem = *_from_problems[0];
  const bool has_app = getToMultiApp()->hasLocalApp(app_idx);

  for (const auto & var_name : _var_names)
  {
    // The target nodes this rank owns and the source degrees of freedom they take their values
    // from; the SCM mesh is replicated, so every rank finds the source node of any target node
    std::vector<std::pair<Node *, dof_id_type>> targets;
    std::vector<numeric_index_type> from_dofs;
    System * const from_sys = find_sys(from_problem.es(), var_name);
    const auto from_sys_num = from_sys->number();
    const auto from_var_num = from_sys->variable_number(var_name);
    if (has_app)
    {
      Moose::ScopedCommSwapper swapper(getToMultiApp()->comm());
      FEProblemBase & to_problem = getToMultiApp()->appProblemBase(app_idx);
      MooseMesh & mesh = _displaced_target_mesh && to_problem.getDisplacedProblem()
                             ? to_problem.getDisplacedProblem()->mesh()
                             : to_problem.mesh();
      if (&var_name == &_var_names.front())
        validateVariableLocations(from_mesh, to_problem);
      System * const to_sys = find_sys(to_problem.es(), var_name);
      const auto to_sys_num = to_sys->number();
      const auto to_var_num = to_sys->variable_number(var_name);
      for (auto * const node : mesh.getMesh().local_node_ptr_range())
        if (node->n_dofs(to_sys_num, to_var_num) > 0)
        {
          const Node * from_node = getFromNode(from_mesh, *node, nodeAssembly(mesh, *node));
          targets.emplace_back(node, node->dof_number(to_sys_num, to_var_num, 0));
          from_dofs.push_back(from_node->dof_number(from_sys_num, from_var_num, 0));
        }
    }

    // Collective on this app's communicator: each rank receives the values of its own list,
    // wherever the assembly they belong to was solved
    std::vector<Real> values;
    from_sys->solution->localize(values, from_dofs);

    if (has_app)
    {
      Moose::ScopedCommSwapper swapper(getToMultiApp()->comm());
      NumericVector<Real> & to_solution = getToMultiApp()->appTransferVector(app_idx, var_name);
      for (const auto i : index_range(targets))
        to_solution.set(targets[i].second, values[i]);
      to_solution.close();
      find_sys(getToMultiApp()->appProblemBase(app_idx).es(), var_name)->update();
    }
  }
}

void
SCMSolutionTransfer::validateVariableLocations(const SubChannelMesh & from_mesh,
                                               FEProblemBase & to_problem)
{
  Node * from_node =
      _pin_transfer ? from_mesh.getPinNode(0, 0, 0) : from_mesh.getChannelNode(0, 0, 0);
  mooseAssert(from_node, "The representative source node must be non-null.");

  FEProblemBase & from_problem = *_from_problems[0];
  const auto transfer_type = _pin_transfer ? "pin" : "subchannel";
  const auto other_transfer_type = _pin_transfer ? "subchannel" : "pin";
  const auto expected_block = _pin_transfer ? "fuel_pins" : "subchannel";
  // A core names the blocks of assembly k <block>_k; the visualization core holds the assemblies
  // of the source core
  const auto n_assemblies = from_mesh.getNumAssemblies();
  const auto blocks = [expected_block, n_assemblies](const MooseMesh & mesh)
  {
    std::set<SubdomainID> ids;
    for (const auto id : mesh.meshSubdomains())
      if (SubChannelAddVariablesAction::isAssemblyBlock(
              mesh.getSubdomainName(id), expected_block, n_assemblies))
        ids.insert(id);
    return ids;
  };
  const auto source_block_ids = blocks(from_mesh);
  const auto target_block_ids = blocks(to_problem.mesh());
  const auto active = [](const MooseVariableFieldBase & var, const std::set<SubdomainID> & ids)
  {
    return !ids.empty() && std::all_of(ids.begin(),
                                       ids.end(),
                                       [&var](const auto id) { return var.activeOnSubdomain(id); });
  };

  for (const auto & var_name : _var_names)
  {
    MooseVariableFieldBase & from_var = from_problem.getVariable(
        0, var_name, Moose::VarKindType::VAR_ANY, Moose::VarFieldType::VAR_FIELD_ANY);
    MooseVariableFieldBase & to_var = to_problem.getVariable(
        0, var_name, Moose::VarKindType::VAR_ANY, Moose::VarFieldType::VAR_FIELD_ANY);
    System * from_sys = find_sys(from_problem.es(), var_name);
    const auto from_sys_num = from_sys->number();
    const auto from_var_num = from_sys->variable_number(var_name);

    if (!active(from_var, source_block_ids) || !active(to_var, target_block_ids) ||
        from_node->n_dofs(from_sys_num, from_var_num) == 0)
      paramError("variable",
                 "The variable '",
                 var_name,
                 "' does not have DOFs on ",
                 transfer_type,
                 " nodes. Use a separate SCMSolutionTransfer with transfer_type = '",
                 other_transfer_type,
                 "' for variables centered on ",
                 other_transfer_type,
                 " nodes.");
  }
}

Node *
SCMSolutionTransfer::getFromNode(const SubChannelMesh & from_mesh,
                                 const Point & node,
                                 const unsigned int assembly)
{
  unsigned int sch_idx =
      _pin_transfer ? from_mesh.pinIndex(node, assembly) : from_mesh.channelIndex(node, assembly);
  unsigned iz = from_mesh.getZIndex(node, assembly);
  return _pin_transfer ? from_mesh.getPinNode(sch_idx, iz, assembly)
                       : from_mesh.getChannelNode(sch_idx, iz, assembly);
}

unsigned int
SCMSolutionTransfer::nodeAssembly(MooseMesh & mesh, const Node & node) const
{
  if (!mesh.getMesh().has_elem_integer("assembly_id"))
    return 0;
  const auto index = mesh.getMesh().get_elem_integer_index("assembly_id");
  // The elements of a node belong to one assembly, since the assemblies of a core do not touch
  const auto & elems = libmesh_map_find(mesh.nodeToElemMap(), node.id());
  return mesh.elemPtr(elems.front())->get_extra_integer(index);
}
