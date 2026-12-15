//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "Action.h"
#include "ActionWarehouse.h"
#include "InputParametersChecksUtils.h"

#include <algorithm>

class PhysicsBase;
class FEProblemBase;

#define registerActionComponent(app_name, component_name)                                          \
  registerMooseAction(app_name, component_name, "list_component")

/// Register an ActionComponent under an alternate alias/name (quoted string) instead of the
/// classname.
#define registerActionComponentAliased(app_name, component_name, alias)                            \
  registerMooseActionAliased(app_name, component_name, alias, "list_component")

/**
 * Base class for components that are defined using an action
 */
class ActionComponent : public Action, public InputParametersChecksUtils<ActionComponent>
{
public:
  static InputParameters validParams();

  ActionComponent(const InputParameters & params);

  virtual void act() override final;

  /// Get the name(s) of the mesh generator(s) created by this component that generates the mesh for it
  /// - this could be a mesh generator in the [Mesh] block
  /// - or a mesh generator created by the component
  const std::vector<MeshGeneratorName> & meshGeneratorNames() const { return _mg_names; }
  /// Return the name of the final mesh generator that contains this component
  /// This may not be one of the mesh generators of the component. If the component's mesh is combined
  /// with or stitched to another component, the combiner/stitcher would be the final mesh generator
  MeshGeneratorName getCurrentTopLevelMeshGeneratorName() const { return _top_mg_name; }
  /// Set the name of the final mesh generator that contains this component
  void setCurrentTopLevelMeshGeneratorName(const MeshGeneratorName & mg_name)
  {
    _top_mg_name = mg_name;
  }
  /// Whether this component has a mesh of its own, which getOwnMeshMeshGeneratorName() names.
  /// We do not make this pure virtual because it would make ActionComponent an abstract class,
  /// making all the helper classes virtually inheriting from ActionComponent also abstract classes
  /// which confuses GCC -Wuninitialized, and we don't want to sprinkle the code
  /// with #pragma GCC diagnostic ignored "-Wuninitialized".
  virtual bool hasMesh() const { mooseError("hasMesh() must be implemented"); }
  /// Return the name of the mesh generator that gives the mesh for this component
  /// This will likely be one of the mesh generators of the component.
  virtual MeshGeneratorName getOwnMeshMeshGeneratorName() const
  {
    mooseError("Component '", name(), "' does not generate a mesh of its own");
  }

  /// Returns the subdomains for the component mesh, if any
  const std::vector<SubdomainName> & blocks() const { return _blocks; }

  /// Return all exterior boundaries of the component, even if some overlap
  virtual const std::vector<BoundaryName> & outerSurfaceBoundaries() const
  {
    mooseError("Not implemented");
  };

  /// Whether \p boundary is one of the component's exterior boundaries
  bool hasExteriorBoundary(const BoundaryName & boundary) const
  {
    const auto & boundaries = outerSurfaceBoundaries();
    return std::find(boundaries.begin(), boundaries.end(), boundary) != boundaries.end();
  }

  /// Return the component volume
  virtual Real volume() const { mooseError("Volume routine is not implemented"); }

  /// Return the component outer boundary area
  virtual Real outerSurfaceArea() const { mooseError("Outer surface area is not implemented"); }

  /// Return the dimension of the component
  unsigned int dimension() const { return _dimension; }

  /// Names of UserObjects that must be constructed before this component's own 'add_user_object'
  /// task, for a dependency that this component cannot express through a UserObjectName-typed
  /// parameter of its own (e.g. because the referenced UserObject's name is only known once looked
  /// up from another, already-built component - such as a boundary condition component finding
  /// the numerical flux UserObject built by the Physics of the flow channel it connects to).
  /// Default empty. See ActionWarehouse::sortUserObjectActions.
  virtual std::vector<UserObjectName> dependsOnUserObjects() const { return {}; }

  /// Merge another component's group into this component's group. The group is shared
  /// (via a shared_ptr) by every component in it, so a single call connects both sides.
  void addConnectedComponent(ActionComponent & component);
  /// Get all components connected to the component group of this component (including itself)
  const std::set<ActionComponent *> & getConnectedComponents() const
  {
    return *_connected_components;
  }

protected:
  // The default implementation of these routines will do nothing as we do not expect all Components
  // to be defining an object of every type
  // These routines are to help define a strictly geometrical component
  virtual void addMeshGenerators() {}
  virtual void addPositionsObject() {}
  virtual void addUserObjects() {}
  virtual void setupComponent() {}

  // These routines can help define a component that also defines a Physics
  /// Used to add variables on a component
  virtual void addSolverVariables() {}
  /// Used to add one or more Physics to be active on the component.
  /// We recommend using the PhysicsComponentInterface instead of overriding this directly
  virtual void addPhysics() {}
  /// Used to add materials or functor materials on a component
  virtual void addMaterials() {}
  /// Used for various checks notably:
  /// - that all ICs in a ComponentInitialConditionInterface are used
  virtual void checkIntegrity() {}

  /// Use this if registering a new task to the derived ActionComponent
  virtual void actOnAdditionalTasks() {}

  /// Add a new required task for all physics deriving from this class
  /// NOTE: This does not register the task, you still need to call registerMooseAction
  void addRequiredTask(const std::string & task) { _required_tasks.insert(task); }

  /// Checks that tasks marked required by parent classes are indeed registered to derived classes
  void checkRequiredTasks() const;

  /// Get problem from action warehouse
  FEProblemBase & getProblem()
  {
    mooseAssert(_awh.problemBase().get(), "There should be a problem");
    return *_awh.problemBase().get();
  }

  /// Get the factory to build (often physics-related but not always) objects (for example a Positions)
  Factory & getFactory() const { return _factory; }

  /// Maximum dimension of the component
  unsigned int _dimension;

  /// Name(s) of the final mesh generator(s) creating the mesh for the component
  std::vector<MeshGeneratorName> _mg_names;
  /// Name of the top-most mesh generator in the hierarchy of MGs on top of the ones generating this component
  MeshGeneratorName _top_mg_name;

  /// Names of the blocks the component is comprised of
  std::vector<SubdomainName> _blocks;

  /// Names of the boundaries on the component outer surface
  std::vector<BoundaryName> _outer_boundaries;

  /// Whether the component setup should be verbose
  const bool _verbose;

  /// Manually keeps track of the tasks required by each component as tasks cannot be inherited
  std::set<std::string> _required_tasks;

  /// Group of components that share a common mesh after junctioning. The shared_ptr is shared by
  /// every member of the group so connectivity updates are visible from any member.
  std::shared_ptr<std::set<ActionComponent *>> _connected_components;
};
