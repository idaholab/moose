//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "DGKernelBase.h"

/**
 * Base class for DG kernels on a vector variable (e.g. MONOMIAL_VEC, LAGRANGE_VEC,
 * RAVIART_THOMAS, NEDELEC_ONE) making use of automatic differentiation: the vector analogue of
 * ADDGKernel.
 *
 * Unlike ADDGKernel, gradients of the solution and of the test functions are not requested by
 * default: for vector variables, and especially H(div) and H(curl) elements, face gradients need
 * second derivatives of the geometric map. A derived class that needs them requests them (e.g.
 * _var.adGradSlnFace(), _var.gradPhiFace()).
 */
class ADVectorDGKernel : public DGKernelBase, public NeighborMooseVariableInterface<RealVectorValue>
{
public:
  static InputParameters validParams();

  ADVectorDGKernel(const InputParameters & parameters);

private:
  void computeElemNeighResidual(Moose::DGResidualType type) override final;
  void computeElemNeighJacobian(Moose::DGJacobianType type) override final;
  void computeOffDiagElemNeighJacobian(Moose::DGJacobianType type,
                                       const MooseVariableFEBase & jvar) override final;
  void computeJacobian() override final;
  void computeOffDiagJacobian(unsigned int jvar) override final;

  /**
   * The residuals of the test functions of one side of the face: raw values for the residual
   * (is_ad = false), AD values for the Jacobian (is_ad = true)
   */
  template <bool is_ad>
  void computeSideResiduals(Moose::DGResidualType type,
                            std::vector<GenericReal<is_ad>> & residuals);

  /// Add the Jacobian of one side (ElementElement or NeighborNeighbor) from its AD residuals
  void addSideJacobian(Moose::DGJacobianType type);

protected:
  const MooseVariableFEBase & variable() const override { return _var; }

  /// Compute this kernel's contribution to the residual at the current quadrature point
  virtual ADReal computeQpResidual(Moose::DGResidualType type) = 0;

  /**
   * Called once per quadrature point, before the loop over the test functions, so that a kernel
   * can compute quantities that do not depend on the test function (e.g. a numerical face flux)
   * once per point rather than once per test function; computeQpResidual is then called for each
   * test function at the same point.
   */
  virtual void precomputeQpResidual(Moose::DGResidualType /*type*/) {}

  /// Variable this kernel operates on
  VectorMooseVariable & _var;

  /// Test functions on the element side
  const VectorVariableTestValue & _test;
  /// Test functions on the neighbor side
  const VectorVariableTestValue & _test_neighbor;

  /// The solution on the element side at the current quadrature points
  const ADVectorVariableValue & _u;
  /// The solution on the neighbor side at the current quadrature points
  const ADVectorVariableValue & _u_neighbor;
};
