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
#include "MeshChangedInterface.h"

#include "libmesh/numeric_vector.h"

class NonlinearSystemBase;

/**
 * Base class for a set of modes on some variables of one nonlinear system. The 'spaces'
 * parameter selects the spaces of the Jacobian that MOOSE gives the modes to: the nullspace, the
 * transpose nullspace, or the near nullspace. Derived classes give the value of each mode at a
 * point. This class projects the values onto the variables.
 */
class NullSpace : public MooseObject, public MeshChangedInterface
{
public:
  static InputParameters validParams();

  NullSpace(const InputParameters & parameters);

  /// The number of modes
  virtual unsigned int numModes() const = 0;

  /**
   * The value of a mode
   * @param mode The mode index
   * @param i The index of the variable in variables()
   * @param p The point in the reference configuration
   * @param tid The thread that evaluates the value
   */
  virtual Real
  value(unsigned int mode, unsigned int i, const Point & p, const THREAD_ID tid) const = 0;

  /**
   * The modes projected onto the variables, with zero entries on the degrees of freedom of
   * other variables. The modes are rebuilt on the first call after the mesh changes.
   */
  const std::vector<libMesh::NumericVector<libMesh::Number> *> & modes();

  /// Whether the modes belong to \p space, which is one of the values of 'spaces'
  bool hasSpace(const std::string & space) const { return _spaces.isValueSet(space); }

  /// The variables that the modes are defined on
  const std::vector<VariableName> & variables() const { return _variables; }

  virtual void meshChanged() override { _modes_current = false; }

protected:
  /// Prepares the data that value() needs on the current mesh. modes() calls it on every process
  /// before each projection.
  virtual void setupModes() {}

  /// The variables that the modes are defined on
  const std::vector<VariableName> & _variables;

  /// The nonlinear system of the variables
  NonlinearSystemBase & _nl;

private:
  /// Builds _nl from the variables and checks that they suit a projection
  NonlinearSystemBase & checkedSystem();

  /// The spaces that the modes belong to
  const MultiMooseEnum & _spaces;

  /// Storage of the projected modes. They are owned here so that libMesh does not reinitialize
  /// them on a system reinit that leaves the degree of freedom numbering unchanged.
  std::vector<std::unique_ptr<libMesh::NumericVector<libMesh::Number>>> _mode_vectors;

  /// Pointers to _mode_vectors in the form that libMesh takes
  std::vector<libMesh::NumericVector<libMesh::Number> *> _modes;

  /// Whether _modes are projected on the current mesh
  bool _modes_current;
};
