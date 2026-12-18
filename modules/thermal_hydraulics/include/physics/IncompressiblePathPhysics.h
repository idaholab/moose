//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "PhysicsBase.h"

/**
 * Creates the objects of a path-integrated incompressible flow loop: the momentum kernel, one
 * energy kernel, time derivative and heat transfer coefficient functor material per segment.
 * It also creates the scalar variables, with initial conditions. The boundary closures (pins on
 * the end nodes and on the reference pressure drop) are supplied by the user.
 */
class IncompressiblePathPhysics : public PhysicsBase
{
public:
  static InputParameters validParams();

  IncompressiblePathPhysics(const InputParameters & params);

protected:
  /// Adds the scalar variables listed by variableValues()
  void addSolverVariables() override;

  /// Adds the initial conditions of the variables listed by variableValues()
  void addInitialConditions() override;

  /// Names and initial values of all the variables this Physics is responsible for
  std::vector<std::pair<std::string, Real>> variableValues() const;

  /// Adds the momentum, energy and time derivative scalar kernels
  void addScalarKernels() override;

  /// Adds the inner and outer pipe wall kernels and time derivatives (wall conjugate heat transfer)
  void addWallKernels();

  /// Adds one heat transfer coefficient functor material per segment, and the axial wall spacings
  void addFunctorMaterials() override;

  /// Name of the functor holding the axial distance between the nodes of segments \p segment and
  /// \p segment + 1 (1-based)
  std::string spacingName(const unsigned int segment) const;

  /// Name of the fluid temperature variable of node \p node
  std::string temperatureName(const unsigned int node) const;

  /// Whether this block creates its upstream end node variable
  bool createsUpstreamNode() const;

  /// Whether this block creates its downstream end node variable
  bool createsDownstreamNode() const;

  /// Name of the fluid temperature variable of node \p k, counted from 0 (upstream end node) to
  /// segment_count + 1 (downstream end node), honoring the end node overrides
  std::string nodeName(const unsigned int k) const;

  /// Name of the heat transfer coefficient functor of segment \p segment (1-based)
  std::string htcName(const unsigned int segment) const;

  /// Number of segments
  const unsigned int _n_seg;

  /// Index of the node preceding the first segment, so several blocks can share one loop
  const unsigned int _offset;

  /// Whether the pipe wall is modeled with inner (Tw<i>) and outer (Two<i>) temperature nodes
  const bool _cht;

  /// Name of the mass flow rate variable
  const NonlinearVariableName _mass_flow_rate;

  /// Name of the reference pressure drop variable
  const NonlinearVariableName _pressure_drop;
};
