//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "THMUtils.h"
#include "MooseUtils.h"
#include "MooseTypes.h"
#include "MooseApp.h"
#include "FEProblemBase.h"
#include "InputParameterWarehouse.h"
#include "MooseObjectParameterName.h"
#include "MooseBase.h"
#include "TransientBase.h"
#include "MooseMesh.h"
#include <set>
#include "libmesh/vector_value.h"
#include "metaphysicl/parallel_dualnumber.h"
#include "metaphysicl/parallel_numberarray.h"
#include "metaphysicl/parallel_semidynamicsparsenumberarray.h"

namespace THM
{

void
computeOrthogonalDirections(const RealVectorValue & n_unnormalized,
                            RealVectorValue & t1,
                            RealVectorValue & t2)
{
  const RealVectorValue n = n_unnormalized.unit();

  if (MooseUtils::absoluteFuzzyEqual(std::abs(n(0)), 1.0))
  {
    t1 = RealVectorValue(0, 1, 0);
    t2 = RealVectorValue(0, 0, 1);
  }
  else
  {
    // Gram-Schmidt process to get first
    RealVectorValue ex(1, 0, 0);
    t1 = ex - (ex * n) * n;
    t1 = t1.unit();

    // use cross-product to get second
    t2 = n.cross(t1);
    t2 = t2.unit();
  }
}

void
allGatherADVectorMap(const Parallel::Communicator & comm,
                     std::map<dof_id_type, std::vector<ADReal>> & this_map)
{
  std::vector<std::map<dof_id_type, std::vector<ADReal>>> all_maps;
  comm.allgather(this_map, all_maps);
  for (auto & one_map : all_maps)
    for (auto & it : one_map)
      this_map[it.first] = it.second;
}

void
allGatherADVectorMapSum(const Parallel::Communicator & comm,
                        std::map<dof_id_type, std::vector<ADReal>> & this_map)
{
  std::vector<std::map<dof_id_type, std::vector<ADReal>>> all_maps;
  comm.allgather(this_map, all_maps);
  this_map.clear();
  for (auto & one_map : all_maps)
    for (auto & it : one_map)
      if (this_map.find(it.first) == this_map.end())
        this_map[it.first] = it.second;
      else
      {
        auto & existing = this_map[it.first];
        for (const auto i : index_range(existing))
          existing[i] += it.second[i];
      }
}

std::string
parseConnectedComponentName(const BoundaryName & connection)
{
  if (connection.find('(') != std::string::npos)
    mooseError("You are using the old connection format 'comp_name(end)'. Please update your input "
               "file to the new one 'comp_name:end'.");

  const auto colon_pos = connection.rfind(':');
  if (colon_pos == std::string::npos)
    mooseError("Incorrect connection specified '",
               connection,
               "'. Valid connection format is 'component_name:end_type'.");
  return connection.substr(0, colon_pos);
}

Real
parseConnectionNormal(const BoundaryName & connection)
{
  const auto colon_pos = connection.rfind(':');
  const auto end_type =
      colon_pos == std::string::npos ? std::string() : connection.substr(colon_pos + 1);
  if (end_type == "in")
    return -1.0;
  else if (end_type == "out")
    return 1.0;
  else
    mooseError("Invalid connection '",
               connection,
               "'. The end type ('",
               end_type,
               "') must be 'in' or 'out'.");
}

bool
implicitTimeIntegrationFlag(MooseApp & app)
{
  const auto trex = dynamic_cast<TransientBase *>(app.getExecutioner());
  if (!trex)
    return true;

  const auto ti_type = trex->getTimeScheme();
  return !(ti_type == Moose::TI_EXPLICIT_TVD_RK_2 || ti_type == Moose::TI_EXPLICIT_MIDPOINT ||
           ti_type == Moose::TI_EXPLICIT_EULER);
}

void
informExperimental(const MooseBase & moose_base)
{
  // Only give info once per type
  static std::set<std::string> informed_types;
  if (informed_types.insert(moose_base.type()).second)
    moose::internal::mooseInfoStreamRepeated(
        moose_base._console,
        moose_base.messagePrefix(true),
        "This class is experimental: its input syntax and behavior are subject to change.");
}

void
connectComponentControllableParam(const MooseBase & component,
                                  const std::string & param,
                                  const std::string & object_type,
                                  const std::string & object_name,
                                  const std::string & object_param)
{
  const std::string & target = object_param.empty() ? param : object_param;
  component.connectControllableParams(param, object_type, object_name, target);

  const auto base_type = component.getMooseApp().getFactory().getValidParams(object_type).getBase();
  component.getMooseApp().getInputParameterWarehouse().addControllableParameterAlias(
      MooseObjectParameterName("component", component.name(), param, "::"),
      MooseObjectParameterName(base_type, object_name, target));
}

std::vector<ConnectedElement>
findConnectedElements(MooseMesh & mesh,
                      const std::vector<BoundaryName> & connections,
                      const MooseBase & component)
{
  const auto & comm = mesh.comm();
  const auto side_list = mesh.buildSideList();

  std::vector<ConnectedElement> connected_elems;
  std::vector<processor_id_type> processor_ids;
  for (const auto & bid : mesh.getBoundaryIDs(connections, true))
  {
    dof_id_type elem_id = libMesh::DofObject::invalid_id;
    for (const auto & side_tuple : side_list)
      if (std::get<2>(side_tuple) == bid)
      {
        elem_id = std::get<0>(side_tuple);
        break;
      }
    // With a distributed mesh, only some ranks see the element; all ranks need the same id
    comm.min(elem_id);
    if (elem_id == libMesh::DofObject::invalid_id)
      mooseError(component.name(), ": could not find an element on one of the 'connections'.");

    // Each rank reports its own id for an element it owns, else 0; the sum gives the owner
    const Elem * elem = mesh.queryElemPtr(elem_id);
    processor_ids.push_back(elem && elem->processor_id() == comm.rank() ? comm.rank() : 0);

    // The neighbor is found on the ranks that see the element, and all ranks agree on it
    dof_id_type neighbor_id = libMesh::DofObject::invalid_id;
    if (elem)
      for (const auto side : make_range(elem->n_sides()))
        if (const Elem * neighbor = elem->neighbor_ptr(side))
          neighbor_id = neighbor->id();
    comm.min(neighbor_id);

    connected_elems.push_back({elem_id, 0, neighbor_id});
  }
  comm.sum(processor_ids);
  for (const auto i : index_range(connected_elems))
    connected_elems[i]._processor_id = processor_ids[i];

  return connected_elems;
}

bool
shouldAddInitialConditions(const MooseBase & component,
                           const FEProblemBase & problem,
                           const std::vector<std::string> & ic_params)
{
  std::string given, missing;
  for (const auto & param : ic_params)
    (component.isParamValid(param) ? given : missing) += " " + param;

  if (!component.getMooseApp().isRestarting())
  {
    if (!missing.empty())
      component.paramError(
          ic_params.front(), "The following initial condition parameters are missing:", missing);
    return true;
  }

  // The restarted values are used
  if (given.empty())
    return false;

  if (!missing.empty())
    component.paramError(
        ic_params.front(),
        "When restarting, either all or none of the initial condition parameters must be given, "
        "but these are missing:",
        missing);

  if (!problem.getParam<bool>("allow_initial_conditions_with_restart"))
    component.paramError(
        ic_params.front(),
        "The initial condition parameters were given while restarting. To override the restarted "
        "values with them, set 'Problem/allow_initial_conditions_with_restart' to true. "
        "Otherwise, remove them.");
  return true;
}
}
