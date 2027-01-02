//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "LevelSetSignAdvectionBC.h"
#include "LevelSetSmoothedSign.h"

registerMooseObject("LevelSetApp", LevelSetSignAdvectionBC);

InputParameters
LevelSetSignAdvectionBC::validParams()
{
  InputParameters params = ADIntegratedBC::validParams();
  params.addClassDescription(
      "The boundary flux $(\\psi_i, S(u) \\vec{v}\\cdot\\hat{n})$ of LevelSetSignAdvection on "
      "boundaries the flow crosses. It uses the interior $S(u)$ at inflow, which is exact while "
      "the interface stays clear of the boundary.");
  params.addRequiredRangeCheckedParam<Real>(
      "epsilon",
      "epsilon > 0",
      "The half width of the interface, across which S(u) goes from -1 to 1.");
  params.addRequiredParam<MooseFunctorName>("velocity",
                                            "The velocity, a vector variable or vector functor.");
  return params;
}

LevelSetSignAdvectionBC::LevelSetSignAdvectionBC(const InputParameters & parameters)
  : ADIntegratedBC(parameters),
    _epsilon(getParam<Real>("epsilon")),
    _velocity(getFunctor<ADRealVectorValue>("velocity"))
{
}

ADReal
LevelSetSignAdvectionBC::computeQpResidual()
{
  return _test[_i][_qp] * LevelSet::smoothedSign(_u[_qp], _epsilon) *
         (_velocity(Moose::ElemSideQpArg{_current_elem, _current_side, _qp, _qrule, _q_point[_qp]},
                    Moose::currentState()) *
          _normals[_qp]);
}
