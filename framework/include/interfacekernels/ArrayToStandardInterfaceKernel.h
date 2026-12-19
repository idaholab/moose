//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ArrayInterfaceKernelBase.h"

/**
 * ArrayToStandardInterfaceKernel is responsible for interfacing physics of an array variable on
 * the primary side and one or more standard variables on the secondary side across subdomains.
 * The values of the standard variables are stacked into one neighbor array in the order they are
 * listed in 'neighbor_var', so derived classes see the neighbor as an array variable with
 * _neighbor_count components: residuals on the secondary side have _neighbor_count rows and
 * Jacobian blocks with respect to a neighbor variable have _neighbor_count columns. All standard
 * neighbor variables must share the finite element type, the blocks, and the system so that they
 * share shape functions.
 *
 * ArrayInterfaceKernelBase assembles a single neighbor variable, so this class assembles the
 * residuals and Jacobians itself and distributes the rows and columns of the neighbor components
 * to the standard variables.
 */
class ArrayToStandardInterfaceKernel : public ArrayInterfaceKernelBase
{
public:
  static InputParameters validParams();

  ArrayToStandardInterfaceKernel(const InputParameters & parameters);

  /// The first neighbor variable, which represents the shape functions of all neighbor variables
  virtual const MooseVariable & neighborVariable() const override
  {
    return *_neighbor_standard_vars[0];
  }

  virtual bool isNeighborVariable(const unsigned int sys_num,
                                  const unsigned int var_num) const override;

  virtual void computeElemNeighResidual(Moose::DGResidualType type) override;
  virtual void computeElemNeighJacobian(Moose::DGJacobianType type) override;
  virtual void computeOffDiagElemNeighJacobian(Moose::DGJacobianType type,
                                               const MooseVariableFEBase & jvar) override;
  virtual void computeElementOffDiagJacobian(unsigned int jvar) override;

  /// Computes the Jacobian rows of all neighbor variables with respect to \p jvar
  virtual void computeNeighborOffDiagJacobian(unsigned int jvar) override;

  /// Computes the Jacobian rows of the neighbor variable \p ivar with respect to \p jvar
  virtual void computeNeighborRowOffDiagJacobian(unsigned int ivar, unsigned int jvar) override;

  virtual void computeResidual() override;
  virtual void computeJacobian() override;
  virtual void computeResidualAndJacobian() override;

protected:
  virtual RealEigenVector computeQpArrayJacobian(Moose::DGJacobianType type) override;

  /**
   * Compute the full Jacobian block of the given type with respect to \p jvar at the current
   * quadrature point. The rows are the primary components for ElementElement and ElementNeighbor
   * and the neighbor components otherwise. If \p jvar is a neighbor variable, which is tested with
   * isNeighborVariable(), the block is with respect to all neighbor components and has
   * _neighbor_count columns; otherwise it has jvar.count() columns. The default returns the
   * diagonal from computeQpArrayJacobian for the ElementElement and NeighborNeighbor blocks of
   * the interface variables and zero otherwise.
   */
  virtual RealEigenMatrix computeQpArrayOffDiagJacobian(Moose::DGJacobianType type,
                                                        const MooseVariableFEBase & jvar) override;

  /// The standard neighbor variables in the order they are listed in 'neighbor_var'
  const std::vector<const MooseVariable *> _neighbor_standard_vars;

  /// Number of neighbor components, one per standard neighbor variable
  const unsigned int _neighbor_count;

  /// Neighbor variable values stacked into one array per quadrature point
  const ArrayVariableValue & _neighbor_value;

  /// Neighbor variable gradients stacked into one array gradient per quadrature point
  const ArrayVariableGradient & _grad_neighbor_value;

  /// Side neighbor shape function, shared by all neighbor variables
  const VariablePhiValue & _phi_neighbor;

  /// Gradient of side neighbor shape function, shared by all neighbor variables
  const VariablePhiGradient & _grad_phi_neighbor;

  /// Side neighbor test function, shared by all neighbor variables
  const VariableTestValue & _test_neighbor;

  /// Gradient of side neighbor test function, shared by all neighbor variables
  const VariableTestGradient & _grad_test_neighbor;

private:
  /// The standard variables in 'neighbor_var', checked for consistency
  std::vector<const MooseVariable *> getStandardNeighborVariables() const;

  /// Index into _neighbor_standard_vars of the neighbor variable with number \p var_num
  /// This API does not distinguish between systems, it's the caller's responsibility to verify
  /// \p var_num is the index into the system of the neighbor variables
  /// Returns libMesh::invalid_uint if not a neighbor
  unsigned int neighborVariableIndex(const unsigned int var_num) const;

  /// Stacks the values and gradients of the standard neighbor variables into the neighbor arrays
  void stackNeighborValues();

  /**
   * Assembles the Jacobian block of the given type for the rows of \p ivar with respect to
   * \p jvar. Of the qp blocks computed with respect to all neighbor components, the row and the
   * column of a standard neighbor variable are selected. \p interface_jvar selects the
   * initQpJacobian or initQpOffDiagJacobian hook.
   */
  void computeElemNeighJacobianBlock(Moose::DGJacobianType type,
                                     const MooseVariableFEBase & ivar,
                                     const MooseVariableFEBase & jvar,
                                     bool interface_jvar);

  /// Neighbor values of the standard neighbor variables
  std::vector<const VariableValue *> _standard_neighbor_values;

  /// Neighbor gradients of the standard neighbor variables
  std::vector<const VariableGradient *> _standard_grad_neighbor_values;

  /// Storage for the stacked neighbor values
  ArrayVariableValue _stacked_neighbor_value;

  /// Storage for the stacked neighbor gradients
  ArrayVariableGradient _stacked_grad_neighbor_value;

  /// Work vector for residual and diag jacobian
  RealEigenVector _work_vector;

  /// Work matrix for off diag jacobian
  RealEigenMatrix _work_matrix;
};
