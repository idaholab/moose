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
registerMooseObject("MooseTestApp", ArrayToStandardPenaltyInterface);

template <typename Base>
InputParameters
ArrayPenaltyInterfaceTempl<Base>::validParams()
{
  InputParameters params = Base::validParams();
  params.addRequiredParam<Real>("penalty", "The penalty coefficient");
  params.addParam<RealEigenMatrix>(
      "coupling_matrix",
      "Matrix C mapping the neighbor components onto the primary components, with one row per "
      "primary component and one column per neighbor component. Defaults to the identity.");
  params.addCoupledVar("primary_coupled_var",
                       "Standard variable evaluated on the primary side that scales the penalty");
  params.addCoupledVar("secondary_coupled_var",
                       "Array variable evaluated on the secondary side whose component sum scales "
                       "the penalty");
  params.addClassDescription("Penalizes the jump u - C v between an array variable u and the "
                             "neighbor components v across an interface.");
  return params;
}

template <typename Base>
ArrayPenaltyInterfaceTempl<Base>::ArrayPenaltyInterfaceTempl(const InputParameters & parameters)
  : Base(parameters),
    _penalty(this->template getParam<Real>("penalty")),
    _coupling(this->isParamValid("coupling_matrix")
                  ? this->template getParam<RealEigenMatrix>("coupling_matrix")
                  : RealEigenMatrix::Identity(_count, _count)),
    _primary_coupled(this->isCoupled("primary_coupled_var")
                         ? &this->coupledValue("primary_coupled_var")
                         : nullptr),
    _primary_coupled_num(this->isCoupled("primary_coupled_var")
                             ? this->coupled("primary_coupled_var")
                             : libMesh::invalid_uint),
    _secondary_coupled(this->isCoupled("secondary_coupled_var")
                           ? &this->coupledArrayNeighborValue("secondary_coupled_var")
                           : nullptr),
    _secondary_coupled_num(this->isCoupled("secondary_coupled_var")
                               ? this->coupled("secondary_coupled_var")
                               : libMesh::invalid_uint)
{
  if (_coupling.rows() != _count || _coupling.cols() != _neighbor_count)
    this->paramError(this->isParamValid("coupling_matrix") ? "coupling_matrix" : "neighbor_var",
                     "The coupling matrix must have one row per primary component (",
                     _count,
                     ") and one column per neighbor component (",
                     _neighbor_count,
                     ")");
}

template <typename Base>
Real
ArrayPenaltyInterfaceTempl<Base>::penaltyScale() const
{
  Real scale = 1;
  if (_primary_coupled)
    scale += (*_primary_coupled)[_qp];
  if (_secondary_coupled)
    scale += (*_secondary_coupled)[_qp].sum();
  return scale;
}

template <typename Base>
void
ArrayPenaltyInterfaceTempl<Base>::computeQpResidual(Moose::DGResidualType type,
                                                    RealEigenVector & residual)
{
  const Real penalty = _penalty * penaltyScale();
  const RealEigenVector jump = _u[_qp] - _coupling * _neighbor_value[_qp];
  switch (type)
  {
    case Moose::Element:
      residual = penalty * _test[_i][_qp] * jump;
      break;

    // The transpose of the coupling matrix maps the jump onto the neighbor components, which keeps
    // the operator symmetric
    case Moose::Neighbor:
      residual = -penalty * _test_neighbor[_i][_qp] * _coupling.transpose() * jump;
      break;
  }
}

template <typename Base>
RealEigenMatrix
ArrayPenaltyInterfaceTempl<Base>::computeQpArrayOffDiagJacobian(Moose::DGJacobianType type,
                                                                const MooseVariableFEBase & jvar)
{
  const bool primary_jvar = jvar.number() == _var.number();
  const bool neighbor_jvar = isNeighborVariable(_sys.number(), jvar.number());
  const bool primary_coupled_jvar = jvar.number() == _primary_coupled_num;
  const bool secondary_coupled_jvar = jvar.number() == _secondary_coupled_num;
  const Real penalty = _penalty * penaltyScale();
  const RealEigenVector jump = _u[_qp] - _coupling * _neighbor_value[_qp];

  // The derivative of the penalty scale is one with respect to w and to every component of z
  switch (type)
  {
    case Moose::ElementElement:
      if (primary_jvar)
        return penalty * _test[_i][_qp] * _phi[_j][_qp] * RealEigenMatrix::Identity(_count, _count);
      if (primary_coupled_jvar)
        return _penalty * _test[_i][_qp] * _phi[_j][_qp] * jump;
      break;
    case Moose::ElementNeighbor:
      if (neighbor_jvar)
        return -penalty * _test[_i][_qp] * _phi_neighbor[_j][_qp] * _coupling;
      if (secondary_coupled_jvar)
        return _penalty * _test[_i][_qp] * _phi_neighbor[_j][_qp] * jump *
               RealEigenVector::Ones(jvar.count()).transpose();
      break;
    case Moose::NeighborElement:
      if (primary_jvar)
        return -penalty * _test_neighbor[_i][_qp] * _phi[_j][_qp] * _coupling.transpose();
      if (primary_coupled_jvar)
        return -_penalty * _test_neighbor[_i][_qp] * _phi[_j][_qp] * _coupling.transpose() * jump;
      break;
    case Moose::NeighborNeighbor:
      if (neighbor_jvar)
        return penalty * _test_neighbor[_i][_qp] * _phi_neighbor[_j][_qp] *
               (_coupling.transpose() * _coupling);
      if (secondary_coupled_jvar)
        return -_penalty * _test_neighbor[_i][_qp] * _phi_neighbor[_j][_qp] *
               _coupling.transpose() * jump * RealEigenVector::Ones(jvar.count()).transpose();
      break;
  }
  return Base::computeQpArrayOffDiagJacobian(type, jvar);
}

template class ArrayPenaltyInterfaceTempl<ArrayInterfaceKernel>;
template class ArrayPenaltyInterfaceTempl<ArrayToStandardInterfaceKernel>;
