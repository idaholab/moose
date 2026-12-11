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
 * Base class of interface kernels with an array variable on the primary side. It assembles the
 * residuals and Jacobians that derived classes compute at quadrature points. Derived classes
 * provide the neighbor variable through neighborVariable() and the neighbor values and shape
 * functions as members.
 */
class ArrayInterfaceKernelBase : public InterfaceKernelBase,
                                 public NeighborMooseVariableInterface<RealEigenVector>
{
public:
  static InputParameters validParams();

  ArrayInterfaceKernelBase(const InputParameters & parameters);

  /// The primary variable that this interface kernel operates on
  virtual const ArrayMooseVariable & variable() const override { return _var; }

  /**
   * Using the passed DGResidual type, selects the correct test function space and residual block,
   * and then calls computeQpResidual
   */
  virtual void computeElemNeighResidual(Moose::DGResidualType type);

  /**
   * Using the passed DGJacobian type, selects the correct test function and trial function spaces
   * and jacobian block, and then calls computeQpArrayJacobian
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

  /// Selects the correct Jacobian type and routine to call for the secondary variable jacobian
  virtual void computeNeighborOffDiagJacobian(unsigned int jvar) override;

  /// Computes the residual for the current side.
  virtual void computeResidual() override;

  /// Computes the jacobian for the current side.
  virtual void computeJacobian() override;

  /// Computes the residual and Jacobian for the current side.
  virtual void computeResidualAndJacobian() override;

protected:
  /**
   * Compute residuals at quadrature points, to be filled in \p residual, which has the size of
   * _count for the primary side and the number of neighbor components for the secondary side.
   */
  virtual void computeQpResidual(Moose::DGResidualType type, RealEigenVector & residual) = 0;

  /**
   * Compute the component-wise diagonal of the Jacobian block of the given type at the current
   * quadrature point. It is used by the default computeQpArrayOffDiagJacobian when the row and
   * column variables are the same variable.
   */
  virtual RealEigenVector computeQpArrayJacobian(Moose::DGJacobianType type);

  /**
   * Compute the full Jacobian block of the given type with respect to \p jvar at the current
   * quadrature point. The row variable is the primary variable for ElementElement and
   * ElementNeighbor and the neighbor variable otherwise. The returned matrix has size
   * (number of components of the row variable) x (jvar.count()). The default returns the
   * diagonal from computeQpArrayJacobian when \p jvar is the row variable and zero otherwise.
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
  /**
   * Gradient of side shape function, the same values as _grad_test viewed without copying as
   * Eigen column vectors of length Moose::dim instead of libMesh vectors, so that it can multiply
   * the (number of components) x Moose::dim matrix _grad_u[_qp], for example in
   * _grad_u[_qp] * _array_grad_test[_i][_qp]
   */
  const MappedArrayVariablePhiGradient & _array_grad_test;

  /// Whether the variable and the neighbor variable are part of the same system
  const bool _same_system;

  /// Number of components of the primary array variable
  const unsigned int _count;

private:
  /// The first variable in 'neighbor_var', checked to be a finite element variable
  const MooseVariableFEBase & getNeighborFieldVariable() const;

  /**
   * Assembles the Jacobian block of the given type with respect to \p jvar. \p interface_jvar
   * indicates whether \p jvar is one of the two interface variables, which selects the
   * initQpJacobian or initQpOffDiagJacobian hook.
   */
  void computeElemNeighJacobianBlock(Moose::DGJacobianType type,
                                     const MooseVariableFEBase & jvar,
                                     bool interface_jvar);

  /// Work vector for residual and diag jacobian
  RealEigenVector _work_vector;

  /// Work matrix for off diag jacobian
  RealEigenMatrix _work_matrix;
};
