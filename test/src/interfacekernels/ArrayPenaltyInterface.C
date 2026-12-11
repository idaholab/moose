//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ArrayPenaltyInterface.h"

registerMooseObject("MooseTestApp", ArrayPenaltyInterface);

InputParameters
ArrayPenaltyInterface::validParams()
{
  InputParameters params = ArrayInterfaceKernel::validParams();
  params.addRequiredParam<Real>("penalty", "The penalty coefficient");
  params.addParam<RealEigenMatrix>(
      "coupling_matrix",
      "Matrix C mapping the neighbor components onto the primary components, with one row per "
      "primary component and one column per neighbor component. Defaults to the identity.");
  params.addClassDescription("Penalizes the jump u - C v between an array variable u and the "
                             "neighbor components v of an array variable or several standard "
                             "variables across an interface.");
  return params;
}

ArrayPenaltyInterface::ArrayPenaltyInterface(const InputParameters & parameters)
  : ArrayInterfaceKernel(parameters),
    _penalty(getParam<Real>("penalty")),
    _coupling(isParamValid("coupling_matrix") ? getParam<RealEigenMatrix>("coupling_matrix")
                                              : RealEigenMatrix::Identity(_count, _count))
{
  if (_coupling.rows() != _count || _coupling.cols() != _neighbor_count)
    paramError(isParamValid("coupling_matrix") ? "coupling_matrix" : "neighbor_var",
               "The coupling matrix must have one row per primary component (",
               _count,
               ") and one column per neighbor component (",
               _neighbor_count,
               ")");
}

void
ArrayPenaltyInterface::computeQpResidual(Moose::DGResidualType type, RealEigenVector & residual)
{
  const RealEigenVector jump = _u[_qp] - _coupling * _neighbor_value[_qp];
  switch (type)
  {
    case Moose::Element:
      residual = _penalty * _test[_i][_qp] * jump;
      break;

    // The transpose of the coupling matrix maps the jump onto the neighbor components, which keeps
    // the operator symmetric
    case Moose::Neighbor:
      residual = -_penalty * _test_neighbor[_i][_qp] * _coupling.transpose() * jump;
      break;
  }
}

RealEigenMatrix
ArrayPenaltyInterface::computeQpArrayOffDiagJacobian(Moose::DGJacobianType type,
                                                     const MooseVariableFEBase & jvar)
{
  const bool primary_jvar = jvar.number() == _var.number();
  const bool neighbor_jvar = isNeighborVariable(jvar.number());
  switch (type)
  {
    case Moose::ElementElement:
      if (primary_jvar)
        return _penalty * _test[_i][_qp] * _phi[_j][_qp] *
               RealEigenMatrix::Identity(_count, _count);
      break;
    case Moose::ElementNeighbor:
      if (neighbor_jvar)
        return -_penalty * _test[_i][_qp] * _phi_neighbor[_j][_qp] * _coupling;
      break;
    case Moose::NeighborElement:
      if (primary_jvar)
        return -_penalty * _test_neighbor[_i][_qp] * _phi[_j][_qp] * _coupling.transpose();
      break;
    case Moose::NeighborNeighbor:
      if (neighbor_jvar)
        return _penalty * _test_neighbor[_i][_qp] * _phi_neighbor[_j][_qp] *
               (_coupling.transpose() * _coupling);
      break;
  }
  return ArrayInterfaceKernel::computeQpArrayOffDiagJacobian(type, jvar);
}
