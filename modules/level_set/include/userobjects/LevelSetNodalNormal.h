//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ElementUserObject.h"
#include "MooseVariableFieldBase.h"

#include "libmesh/dense_vector.h"

#include <mutex>

class AuxiliarySystem;

/**
 * Computes the interface normal at the nodes from a lumped L2 projection of the gradient of a
 * level set, as in Quezada de Luna et al. (2019), and stores it in a vector auxiliary variable.
 */
class LevelSetNodalNormal : public ElementUserObject
{
public:
  static InputParameters validParams();

  LevelSetNodalNormal(const InputParameters & parameters);

  virtual void initialize() override;
  virtual void execute() override;
  virtual void threadJoin(const UserObject & uo) override;
  virtual void finalize() override;

protected:
  /// The auxiliary system that holds the normal
  AuxiliarySystem & _aux;

  /// The vector auxiliary variable the normal is stored in
  const MooseVariableFieldBase & _normal;

  /// The shape functions of the normal
  const VectorVariablePhiValue & _phi;

  /// The gradient of the level set
  const VariableGradient & _grad_level_set;

  /// The degrees of freedom of the normal on the current element
  std::vector<dof_id_type> _dof_indices;

  /// The degrees of freedom the current element's gradient magnitude goes to, after constraining
  std::vector<dof_id_type> _magnitude_dof_indices;

  /// Whether the normal is scaled to unit length, rather than by the projected gradient magnitude
  const bool _unit;

  /// The contributions of the current element to the projection
  DenseVector<Number> _local;

  /// The contributions of the current element to the projection of the gradient magnitude
  DenseVector<Number> _local_magnitude;

  /// The projection of the gradient magnitude, at each degree of freedom of the normal
  std::unique_ptr<NumericVector<Number>> _magnitude;

  /// Guards the threaded additions to the auxiliary solution
  static std::mutex _mutex;
};
