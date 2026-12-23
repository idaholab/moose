//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "TestElementQuadrature.h"

#include "MooseArray.h"

InputParameters
TestElementQuadrature::validParams()
{
  InputParameters params = emptyInputParameters();
  params.addRangeCheckedParam<Real>(
      "factor", 0.5, "factor > 0", "Multiplier of the quadrature weights beyond the interface.");
  params.addParam<Real>("interface", 0.5, "Position of the interface along x.");
  return params;
}

TestElementQuadrature::TestElementQuadrature(const InputParameters & params)
  : XFEMInterface(params),
    _factor(params.get<Real>("factor")),
    _interface(params.get<Real>("interface"))
{
}

bool
TestElementQuadrature::multipliers(MooseArray<Real> & weights,
                                   const MooseArray<Point> & q_points) const
{
  weights.resize(q_points.size());
  for (const auto qp : make_range(q_points.size()))
    weights[qp] = q_points[qp](0) > _interface ? _factor : 1.0;
  return true;
}

bool
TestElementQuadrature::getXFEMWeights(MooseArray<Real> & weights,
                                      const Elem * /*elem*/,
                                      libMesh::QBase * /*qrule*/,
                                      const MooseArray<Point> & q_points)
{
  return multipliers(weights, q_points);
}

bool
TestElementQuadrature::getXFEMFaceWeights(MooseArray<Real> & weights,
                                          const Elem * /*elem*/,
                                          libMesh::QBase * /*qrule*/,
                                          const MooseArray<Point> & q_points,
                                          unsigned int /*side*/)
{
  return multipliers(weights, q_points);
}
