//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ImmersedDerivativeJump.h"
#include "FEProblemBase.h"
#include "ImmersedIGA.h"

#include "libmesh/elem.h"
#include "libmesh/fe_map.h"

#include <algorithm>

registerMooseObject("ImmersedBoundaryMethodApp", ImmersedDerivativeJump);

InputParameters
ImmersedDerivativeJump::validParams()
{
  auto params = ADDGKernel::validParams();
  params.addClassDescription("Ghost penalty on the faces of cut cells: penalizes the jumps of "
                             "the first and second normal derivatives of a scalar, a velocity "
                             "component or (scaling = pressure) the pressure.");
  params.addRangeCheckedParam<Real>(
      "ghost_penalty",
      0.01,
      "ghost_penalty > 0",
      "Dimensionless coefficient gamma_1 of the first normal derivative jump term.");
  params.addRangeCheckedParam<Real>(
      "second_ghost_penalty",
      0.001,
      "second_ghost_penalty > 0",
      "Dimensionless coefficient gamma_2 of the second normal derivative jump term. A spline of "
      "degree p is C^(p-1) inside a patch, so a quadratic spline sees only this term.");
  params.addRangeCheckedParam<Real>(
      "coefficient",
      1.0,
      "coefficient > 0",
      "Coefficient of the operator being stabilized: the diffusivity of -div(k grad u), or "
      "the dynamic viscosity for a velocity component or the pressure.");
  MooseEnum scaling("velocity pressure", "velocity");
  params.addParam<MooseEnum>(
      "scaling",
      scaling,
      "velocity: gamma_1 k h [d_n u][d_n v] + gamma_2 k h^3 [d_nn u][d_nn v]. pressure: the "
      "pressure ghost penalty -gamma_1 h^3 / k [d_n p][d_n q] - gamma_2 h^5 / k [d_nn p][d_nn q], "
      "which carries the sign of the pressure stabilization in the INSMass row.");
  params.addParam<SubdomainID>(
      "cut_block_id",
      "If supplied, stabilize only faces with at least one element in this cut block.");
  return params;
}

ImmersedDerivativeJump::ImmersedDerivativeJump(const InputParameters & parameters)
  : ADDGKernel(parameters),
    _ghost_penalty(getParam<Real>("ghost_penalty") * getParam<Real>("coefficient")),
    _second_ghost_penalty(getParam<Real>("second_ghost_penalty") * getParam<Real>("coefficient")),
    _pressure(getParam<MooseEnum>("scaling") == "pressure"),
    _coefficient(getParam<Real>("coefficient")),
    _cut_id(isParamValid("cut_block_id") ? getParam<SubdomainID>("cut_block_id")
                                         : Elem::invalid_subdomain_id),
    _dof_values(_var.adDofValues()),
    _neighbor_dof_values(_var.adDofValuesNeighbor()),
    _fe(libMesh::FEBase::build(_mesh.dimension(), _var.feType()))
{
  // Requested here and nowhere else, so that libMesh computes second derivatives only on the
  // stabilized faces. The rational basis has no closed form second derivatives in libMesh,
  // and a request through the variable would make every volume, face and Dirac point of the
  // whole mesh compute them by finite differences.
  _fe->get_d2phi();
}

void
ImmersedDerivativeJump::initialSetup()
{
  _weighting = dynamic_cast<const ImmersedIGA *>(_fe_problem.getXFEM().get());
  if (!_weighting)
    mooseError("ImmersedDerivativeJump requires [ImmersedIGA].");
  if (isParamValid("cut_block_id") && !_mesh.meshSubdomains().count(_cut_id))
    paramError("cut_block_id", "The selected cut block does not exist on the mesh.");
  if (_var.order() > SECOND)
    paramError("variable", "This penalty controls normal derivatives through degree two.");
}

void
ImmersedDerivativeJump::precalculateResidual()
{
  _face = nullptr;
  if (_cut_id != Elem::invalid_subdomain_id && _current_elem->subdomain_id() != _cut_id &&
      _neighbor_elem->subdomain_id() != _cut_id)
    return;

  // The shape derivatives depend only on the geometry, so each face computes them once. An
  // entry is valid only for the exact points it was built from.
  auto & shapes = _shapes[std::make_pair(_current_elem->id(), _current_side)];
  if (shapes.points.size() != _q_point.size() ||
      !std::equal(shapes.points.begin(), shapes.points.end(), _q_point.data()))
  {
    shapes.points.assign(_q_point.data(), _q_point.data() + _q_point.size());
    secondNormalDerivatives(*_current_elem, shapes.element);
    secondNormalDerivatives(*_neighbor_elem, shapes.neighbor);
  }
  mooseAssert(shapes.element.size() == _dof_values.size() &&
                  shapes.neighbor.size() == _neighbor_dof_values.size(),
              "Each shape function must match one degree of freedom");
  _face = &shapes;
}

void
ImmersedDerivativeJump::secondNormalDerivatives(const Elem & elem,
                                                std::vector<std::vector<Real>> & d_nn)
{
  std::vector<Point> reference;
  libMesh::FEMap::inverse_map(elem.dim(), &elem, _q_point.stdVector(), reference);
  _fe->reinit(&elem, &reference);
  const auto & d2phi = _fe->get_d2phi();
  d_nn.resize(d2phi.size());
  for (const auto i : index_range(d2phi))
  {
    d_nn[i].resize(_q_point.size());
    for (const auto qp : make_range(_q_point.size()))
      d_nn[i][qp] = (d2phi[i][qp] * _normals[qp]) * _normals[qp];
  }
}

ADReal
ImmersedDerivativeJump::computeQpResidual(Moose::DGResidualType type)
{
  if (!_face)
    return 0;

  const bool on_element = type == Moose::Element;
  const auto & n = _normals[_qp];
  if (_i == 0)
  {
    if (_qp == 0)
      _h = std::min(_current_elem->hmin(), _neighbor_elem->hmin());
    // DG assembly uses the masked face JxW. This stabilization integrates across the full face.
    // The ghost penalties are applied below; this factor is the shared face scaling.
    Real factor = (on_element ? 1.0 : -1.0) * _h / _weighting->indicator(_q_point[_qp]);
    // INSMass carries -q div(u) - tau grad(q).grad(p), so a stabilizing pressure term enters
    // with a negative sign. The velocity scaling already multiplied gamma by the coefficient;
    // dividing twice gives the gamma h^3 / k and gamma h^5 / k of the pressure ghost penalty.
    if (_pressure)
      factor *= -_h * _h / (_coefficient * _coefficient);
    _first = _ghost_penalty * factor * ((_grad_u[_qp] - _grad_u_neighbor[_qp]) * n);
    ADReal jump = 0;
    for (const auto j : index_range(_face->element))
      jump += _dof_values[j] * _face->element[j][_qp];
    for (const auto j : index_range(_face->neighbor))
      jump -= _neighbor_dof_values[j] * _face->neighbor[j][_qp];
    _second = (_second_ghost_penalty * factor * _h * _h) * jump;
  }
  const auto & grad = on_element ? _grad_test : _grad_test_neighbor;
  const auto & d_nn = on_element ? _face->element : _face->neighbor;
  return _first * (grad[_i][_qp] * n) + _second * d_nn[_i][_qp];
}
