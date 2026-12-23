//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "MooseTypes.h"
#include "Action.h"
#include "ActionWarehouse.h"
#include "MooseBase.h"

#include "libmesh/parallel.h"

class FEProblemBase;
class MooseApp;
class MooseMesh;

namespace THM
{

/**
 * Computes two unit vectors orthogonal to the given vector
 *
 * The input vector need not be normalized; it will be normalized within this function.
 *
 * @param[in] n_unnormalized   Vector for which to find orthogonal directions
 * @param[out] t1   First orthogonal unit vector
 * @param[out] t2   Second orthogonal unit vector
 */
void computeOrthogonalDirections(const RealVectorValue & n_unnormalized,
                                 RealVectorValue & t1,
                                 RealVectorValue & t2);

/**
 * Parallel gather of a map of DoF ID to AD vector
 *
 * @param[in] comm  Parallel communicator
 * @param[inout] this_map  Data map
 */
void allGatherADVectorMap(const Parallel::Communicator & comm,
                          std::map<dof_id_type, std::vector<ADReal>> & this_map);

/**
 * Parallel gather of a map of DoF ID to AD vector
 *
 * In contrast to \c allGatherADVectorMap, this function does not assume that
 * each of the maps from the different processors have unique keys; it applies
 * a sum if the key exists on multiple processors.
 *
 * @param[in] comm  Parallel communicator
 * @param[inout] this_map  Data map
 */
void allGatherADVectorMapSum(const Parallel::Communicator & comm,
                             std::map<dof_id_type, std::vector<ADReal>> & this_map);

/**
 * Parses the component name out of a flow channel boundary connection string of the form
 * 'component_name:in' or 'component_name:out', used by ActionComponents connecting to a
 * FlowChannel1PhaseAC boundary (e.g. FlowBoundary1PhaseAC's 'input' parameter, or a junction's
 * 'connections' parameter). Errors if the string does not have a recognized 'component_name:end'
 * format.
 */
std::string parseConnectedComponentName(const BoundaryName & connection);

/**
 * Parses the outward normal direction implied by a flow channel boundary connection string of the
 * form 'component_name:in' or 'component_name:out' (see parseConnectedComponentName): -1 at the
 * ':in' end, +1 at the ':out' end. Errors if the end type is not 'in' or 'out'.
 */
Real parseConnectionNormal(const BoundaryName & connection);

/**
 * Whether an implicit time integration scheme is being used by the given app's executioner (see
 * e.g. ADRDG3EqnMaterial/ADNumericalFlux3EqnDGKernel/ADBoundaryFlux3EqnBC's 'implicit' parameter).
 * True if there is no transient executioner (e.g. Steady) or its time scheme is not one of the
 * legacy explicit integrators that need this flag set.
 */
bool implicitTimeIntegrationFlag(MooseApp & app);

/**
 * Informs the user that a class is experimental, once per registered type.
 *
 * @param[in] moose_base  The MooseBase being constructed
 */
void informExperimental(const MooseBase & moose_base);

/**
 * Makes a controllable parameter of an ActionComponent controllable the way classic THM
 * Components are, and passes the control on to the MOOSE object that uses it
 *
 * The parameter is connected to the object's parameter (see
 * MooseBase::connectControllableParams()), which makes it controllable by the name the framework
 * gives an Action's parameters. It is also given the classic name, 'component/<name>/<param>'
 * (see Component::connectObject()), so that the controls and postprocessors written for classic
 * Components work unchanged.
 *
 * The parameter must have been declared controllable in the component's validParams().
 *
 * @param[in] component  The ActionComponent
 * @param[in] param  Name of the component's controllable parameter
 * @param[in] object_type  Type of the object, added by the component, that uses the parameter
 * @param[in] object_name  Name of the object
 * @param[in] object_param  Name of the object's parameter; defaults to \p param
 */
void connectComponentControllableParam(const MooseBase & component,
                                       const std::string & param,
                                       const std::string & object_type,
                                       const std::string & object_name,
                                       const std::string & object_param = "");

/// An element on a connection boundary, and the processor that owns it
struct ConnectedElement
{
  /// ID of the element
  dof_id_type _elem_id;
  /// ID of the processor that owns the element
  processor_id_type _processor_id;
  /// ID of the neighbor of the element on the same block as the element (not the neighbor across
  /// the connection), which is invalid if there is none
  dof_id_type _neighbor_elem_id;
};

/**
 * Finds an element on each connection boundary of an ActionComponent, such as a junction, the
 * processor that owns it, and its neighbor. This must be called on all processors, since they agree
 * on the results with parallel communication. The mesh may be distributed.
 *
 * @param[in] mesh  The mesh
 * @param[in] connections  The boundaries to find an element on
 * @param[in] component  The ActionComponent, used in error messages
 * @return The element on each boundary, in the order of \p connections
 */
std::vector<ConnectedElement> findConnectedElements(MooseMesh & mesh,
                                                    const std::vector<BoundaryName> & connections,
                                                    const MooseBase & component);

/**
 * Determines whether a component should add the initial conditions that are given by a set of its
 * parameters.
 *
 * Without a restart, all of the parameters are required. With a restart, the parameters are
 * optional: if none are given, the restarted values are used, and if all are given, they override
 * the restarted values, which requires the problem parameter
 * 'allow_initial_conditions_with_restart' to be true. Giving only some of the parameters is an
 * error, since the initial conditions of a component are computed from all of them together.
 *
 * This must be called after the problem has been created.
 *
 * @param[in] component  The component, used to report errors
 * @param[in] problem  The problem
 * @param[in] ic_params  Names of the parameters of the component that give the initial conditions
 * @return Whether the initial conditions should be added
 */
bool shouldAddInitialConditions(const MooseBase & component,
                                const FEProblemBase & problem,
                                const std::vector<std::string> & ic_params);

/**
 * Gets the ActionComponent with a given name, which must be of a given type
 *
 * A parameter error is reported if the component does not exist or is not of type \p T.
 *
 * @tparam T  Type that the component must have
 * @param[in] awh  Action warehouse containing the components
 * @param[in] caller  Object requesting the component, used to report errors
 * @param[in] param  Name of the parameter of \p caller that provides the component name
 * @param[in] comp_name  Name of the component
 * @param[in] type_name  Name of the type to report in the error if the component is not of type \p
 * T; this is the name of the classic component (e.g., 'HeatStructureBase'), which differs from the
 * name of \p T
 */
template <typename T>
const T &
getComponent(const ActionWarehouse & awh,
             const MooseBase & caller,
             const std::string & param,
             const std::string & comp_name,
             const std::string & type_name)
{
  for (const auto & action : awh.getActionListByName("list_component"))
    if (action->name() == comp_name)
    {
      if (const auto * comp = dynamic_cast<const T *>(action))
        return *comp;
      caller.paramError(param, "The component '", comp_name, "' is not of type '", type_name, "'");
    }
  caller.paramError(param, "The component '", comp_name, "' does not exist");
}
}
