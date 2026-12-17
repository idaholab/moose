//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "MooseObject.h"
#include "BoundaryRestrictableRequired.h"
#include "FunctionInterface.h"
#include "MooseVariableInterface.h"

/**
 * Base class for an essential boundary condition that libMesh imposes as a DirichletBoundary.
 *
 * libMesh interpolates prescribedValue() at the boundary vertices. It then computes the remaining
 * boundary degree of freedom values by an L2 projection onto each boundary edge and face, with the
 * lower-dimensional values held fixed. A nodal Dirichlet boundary condition sets only the first
 * degree of freedom at each node. That is wrong on a modal basis such as HIERARCHIC above first
 * order.
 *
 * libMesh also enforces the constraint. Assembly applies it to the element residuals and Jacobians
 * with DofMap::constrain_element_vector() and DofMap::constrain_element_matrix(). The nonlinear
 * solver writes the prescribed values into each iterate and sets the
 * constrained residual and Jacobian rows. So this object computes no residual, and users cannot
 * enable or disable it.
 */
class LibmeshDirichletBCBase : public MooseObject,
                               public BoundaryRestrictableRequired,
                               public FunctionInterface,
                               public MooseVariableInterface<Real>
{
public:
  static InputParameters validParams();

  LibmeshDirichletBCBase(const InputParameters & parameters);

  /**
   * Evaluate the prescribed value at a point, at a given time. libMesh projects this value, so it
   * must be defined everywhere on the boundary.
   * @param p The point to evaluate the value at
   * @param time The time to evaluate the value at
   * @returns The prescribed value
   */
  virtual Real prescribedValue(const libMesh::Point & p, Real time) const = 0;

  /// Whether prescribedValue() stays the same for the whole simulation. Otherwise libMesh
  /// reprojects it before each solve.
  virtual bool isConstant() const = 0;

  /// Whether prescribedValue() is zero everywhere for the whole simulation
  virtual bool isHomogeneous() const = 0;

  /// The variable this boundary condition constrains
  const MooseVariableFE<Real> & variable() const { return _var; }

protected:
  /// The variable this boundary condition constrains
  const MooseVariableFE<Real> & _var;
};
