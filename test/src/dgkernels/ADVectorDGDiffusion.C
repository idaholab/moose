//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ADVectorDGDiffusion.h"
#include "MooseVariableFE.h"

#include "libmesh/utility.h"

registerMooseObject("MooseTestApp", ADVectorDGDiffusion);

InputParameters
ADVectorDGDiffusion::validParams()
{
  InputParameters params = ADVectorDGKernel::validParams();
  params.addRequiredParam<Real>("sigma", "Penalty parameter");
  params.addRequiredParam<Real>(
      "epsilon", "Symmetry parameter (-1: symmetric, 1: non-symmetric, 0: incomplete)");
  params.addParam<MaterialPropertyName>("diff", 1., "The diffusion coefficient");
  params.addClassDescription("Interior penalty DG kernel for the diffusion of a vector variable");
  return params;
}

ADVectorDGDiffusion::ADVectorDGDiffusion(const InputParameters & parameters)
  : ADVectorDGKernel(parameters),
    _grad_test(_var.gradPhiFace()),
    _grad_test_neighbor(_var.gradPhiFaceNeighbor()),
    _grad_u(_var.adGradSlnFace()),
    _grad_u_neighbor(_var.adGradSlnNeighbor()),
    _epsilon(getParam<Real>("epsilon")),
    _sigma(getParam<Real>("sigma")),
    _diff(getADMaterialProperty<Real>("diff")),
    _diff_neighbor(getNeighborADMaterialProperty<Real>("diff")),
    _h_elem(0)
{
}

void
ADVectorDGDiffusion::initQpResidual(Moose::DGResidualType /*type*/)
{
  const int elem_b_order = std::max(libMesh::Order(1), _var.order());
  _h_elem = _current_elem_volume / _current_side_volume * 1.0 / Utility::pow<2>(elem_b_order);
}

ADReal
ADVectorDGDiffusion::computeQpResidual(Moose::DGResidualType type)
{
  // average normal flux {D grad(u) n} and jump [u]
  const ADRealVectorValue flux =
      0.5 * (_diff[_qp] * _grad_u[_qp] * _normals[_qp] +
             _diff_neighbor[_qp] * _grad_u_neighbor[_qp] * _normals[_qp]);
  const ADRealVectorValue jump = _u[_qp] - _u_neighbor[_qp];

  ADReal r = 0.0;
  switch (type)
  {
    case Moose::Element:
      r -= flux * _test[_i][_qp];
      r += _epsilon * 0.5 * jump * (_diff[_qp] * _grad_test[_i][_qp] * _normals[_qp]);
      r += _sigma / _h_elem * jump * _test[_i][_qp];
      break;

    case Moose::Neighbor:
      r += flux * _test_neighbor[_i][_qp];
      r += _epsilon * 0.5 * jump *
           (_diff_neighbor[_qp] * _grad_test_neighbor[_i][_qp] * _normals[_qp]);
      r -= _sigma / _h_elem * jump * _test_neighbor[_i][_qp];
      break;
  }

  return r;
}
