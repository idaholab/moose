//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "InterfaceKernelBase.h"
#include "MooseVariableFE.h"

/**
 * ArrayInterfaceKernel is responsible for interfacing physics of an array variable on the primary
 * side across subdomains. The secondary side is either a single array variable or several standard
 * variables listed in 'neighbor_var'. Several standard variables are stacked into one neighbor
 * array of size _neighbor_count, so derived classes treat both cases alike: _neighbor_value holds
 * one entry per neighbor component, residuals on the secondary side have size _neighbor_count, and
 * Jacobian blocks with respect to the neighbor have _neighbor_count columns. All standard neighbor
 * variables must share the finite element type and the blocks so that they share shape functions.
 */
class ArrayInterfaceKernel : public InterfaceKernelBase,
                             public NeighborMooseVariableInterface<RealEigenVector>
{
public:
  static InputParameters validParams();

  ArrayInterfaceKernel(const InputParameters & parameters);

  /// The primary variable that this interface kernel operates on
  virtual const ArrayMooseVariable & variable() const override { return _var; }

  /// The first neighbor variable, which represents the shape functions of all neighbor variables
  virtual const MooseVariableFEBase & neighborVariable() const override
  {
    return *_neighbor_vars[0];
  }

  virtual bool isNeighborVariable(unsigned int var_num) const override;

  /**
   * Using the passed DGResidual type, selects the correct test function space and residual block,
   * and then calls computeQpResidual
   */
  virtual void computeElemNeighResidual(Moose::DGResidualType type);

  /**
   * Using the passed DGJacobian type, selects the correct test function and trial function spaces
   * and jacobian block, and then calls computeQpArrayOffDiagJacobian
   */
  virtual void computeElemNeighJacobian(Moose::DGJacobianType type);

  /**
   * Using the passed DGJacobian type, selects the correct test function and trial function spaces
   * and jacobian block, and then calls computeQpArrayOffDiagJacobian with the passed jvar
   */
  virtual void computeOffDiagElemNeighJacobian(Moose::DGJacobianType type,
                                               const MooseVariableFEBase & jvar);

  /// Selects the correct Jacobian type and routine to call for the primary variable jacobian
  virtual void computeElementOffDiagJacobian(unsigned int jvar) override;

  /// Computes the Jacobian rows of all neighbor variables with respect to \p jvar
  virtual void computeNeighborOffDiagJacobian(unsigned int jvar) override;

  /// Computes the Jacobian rows of the neighbor variable \p ivar with respect to \p jvar
  virtual void computeNeighborRowOffDiagJacobian(unsigned int ivar, unsigned int jvar) override;

  /// Computes the residual for the current side.
  virtual void computeResidual() override;

  /// Computes the jacobian for the current side.
  virtual void computeJacobian() override;

  /// Computes the residual and Jacobian for the current side.
  virtual void computeResidualAndJacobian() override;

protected:
  /**
   * Compute residuals at quadrature points, to be filled in \p residual, which has the size of
   * _count for the primary side and _neighbor_count for the secondary side.
   */
  virtual void computeQpResidual(Moose::DGResidualType type, RealEigenVector & residual) = 0;

  /**
   * Compute the component-wise diagonal of the Jacobian block of the given type at the current
   * quadrature point. It is used by the default computeQpArrayOffDiagJacobian for the
   * ElementElement and NeighborNeighbor blocks.
   */
  virtual RealEigenVector computeQpArrayJacobian(Moose::DGJacobianType type);

  /**
   * Compute the full Jacobian block of the given type with respect to \p jvar at the current
   * quadrature point. The rows are the primary components for ElementElement and ElementNeighbor
   * and the neighbor components otherwise. If \p jvar is a neighbor variable, which is tested with
   * isNeighborVariable(), the block is with respect to all neighbor components and has
   * _neighbor_count columns; otherwise it has jvar.count() columns. The default returns the
   * diagonal from computeQpArrayJacobian for the ElementElement and NeighborNeighbor blocks of
   * the interface variables and zero otherwise.
   * The names differ from computeQpJacobian and computeQpOffDiagJacobian because
   * InterfaceKernelBase already declares those with the same arguments and a Real return type.
   */
  virtual RealEigenMatrix computeQpArrayOffDiagJacobian(Moose::DGJacobianType type,
                                                        const MooseVariableFEBase & jvar);

  /**
   * Put necessary evaluations depending on qp but independent on test functions here
   */
  virtual void initQpResidual(Moose::DGResidualType /* type */) {}

  /**
   * Put necessary evaluations depending on qp but independent on test and shape functions here
   */
  virtual void initQpJacobian(Moose::DGJacobianType /* type */) {}

  /**
   * Put necessary evaluations depending on qp but independent on test and shape functions here for
   * off-diagonal Jacobian assembly
   */
  virtual void initQpOffDiagJacobian(Moose::DGJacobianType /* type */,
                                     const MooseVariableFEBase & /* jvar */)
  {
  }

  /// The primary side array variable
  ArrayMooseVariable & _var;

  /// Normal vectors at the quadrature points
  const MooseArray<Point> & _normals;

  /// Normals in type of Eigen map
  const std::vector<Eigen::Map<RealDIMValue>> & _array_normals;

  /// Holds the current solution at the current quadrature point on the face.
  const ArrayVariableValue & _u;

  /// Holds the current solution gradient at the current quadrature point on the face.
  const ArrayVariableGradient & _grad_u;

  /// shape function
  const ArrayVariablePhiValue & _phi;

  /// Shape function gradient
  const ArrayVariablePhiGradient & _grad_phi;

  /// Side shape function.
  const ArrayVariableTestValue & _test;

  /// Gradient of side shape function
  const ArrayVariableTestGradient & _grad_test;
  const MappedArrayVariablePhiGradient & _array_grad_test;

  /// The neighbor variables: a single array variable or one or more standard variables
  const std::vector<const MooseVariableFEBase *> _neighbor_vars;

  /// The neighbor array variable, nullptr if the neighbor variables are standard variables
  const ArrayMooseVariable * const _neighbor_array_var;

  /// Number of neighbor components, the sum of the component counts of the neighbor variables
  const unsigned int _neighbor_count;

  /// Neighbor variable values stacked into one array per quadrature point
  const ArrayVariableValue & _neighbor_value;

  /// Neighbor variable gradients stacked into one array gradient per quadrature point
  const ArrayVariableGradient & _grad_neighbor_value;

  /// Side neighbor shape function.
  const ArrayVariablePhiValue & _phi_neighbor;

  /// Gradient of side neighbor shape function
  const ArrayVariablePhiGradient & _grad_phi_neighbor;

  /// Side neighbor test function
  const ArrayVariableTestValue & _test_neighbor;

  /// Gradient of side neighbor test function
  const ArrayVariableTestGradient & _grad_test_neighbor;

  /// Whether the variable and the neighbor variables are part of the same system
  const bool _same_system;

  /// Number of components of the primary array variable
  const unsigned int _count;

private:
  /// The neighbor variables listed in 'neighbor_var', checked for consistency
  std::vector<const MooseVariableFEBase *> getNeighborVariables();

  /// Stacks the values and gradients of standard neighbor variables into the neighbor arrays
  void stackNeighborValues();

  /// Index into _neighbor_vars of the neighbor variable with number \p var_num, or -1 if none
  int neighborVariableIndex(unsigned int var_num) const;

  /**
   * Assembles the Jacobian block of the given type for the rows of \p ivar with respect to
   * \p jvar. For a neighbor \p jvar, \p jvar_block selects the columns of the block computed
   * with respect to all neighbor components. \p interface_jvar selects the initQpJacobian or
   * initQpOffDiagJacobian hook.
   */
  void computeElemNeighJacobianBlock(Moose::DGJacobianType type,
                                     const MooseVariableFEBase & ivar,
                                     const MooseVariableFEBase & jvar,
                                     bool interface_jvar);

  /// Neighbor values of the standard neighbor variables, empty for an array neighbor
  std::vector<const VariableValue *> _standard_neighbor_values;

  /// Neighbor gradients of the standard neighbor variables, empty for an array neighbor
  std::vector<const VariableGradient *> _standard_grad_neighbor_values;

  /// Storage for the stacked neighbor values of standard neighbor variables
  ArrayVariableValue _stacked_neighbor_value;

  /// Storage for the stacked neighbor gradients of standard neighbor variables
  ArrayVariableGradient _stacked_grad_neighbor_value;

  /// Work vector for residual and diag jacobian
  RealEigenVector _work_vector;

  /// Work matrix for off diag jacobian
  RealEigenMatrix _work_matrix;
};
