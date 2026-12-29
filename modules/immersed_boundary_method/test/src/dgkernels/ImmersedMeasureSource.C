//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ImmersedMeasureSource.h"
#include "Assembly.h"
#include "ADUtils.h"

#include <cmath>

registerMooseObject("ImmersedBoundaryMethodTestApp", ImmersedMeasureSource);

InputParameters
ImmersedMeasureSource::validParams()
{
  auto params = ADDGKernel::validParams();
  params.addClassDescription("Check both cell measures and the shared face in measures.i.");
  return params;
}

ImmersedMeasureSource::ImmersedMeasureSource(const InputParameters & parameters)
  : ADDGKernel(parameters), _face_weights(_assembly.adJxWFace())
{
}

ADReal
ImmersedMeasureSource::computeQpResidual(Moose::DGResidualType type)
{
  if (raw_value(_face_weights[_qp]) != _JxW[_qp])
    mooseError("The AD and ordinary face weights differ.");
  if (!(std::abs(_current_elem_volume - 0.275) < 1e-12 &&
        std::abs(_neighbor_elem_volume - 0.275) < 1e-12 &&
        std::abs(_current_side_volume - 0.55) < 1e-12))
    mooseError("Inconsistent immersed cell or face measures.");
  const bool element = type == Moose::Element;
  const auto & test = element ? _test : _test_neighbor;
  const Real other = element ? _neighbor_elem_volume : _current_elem_volume;
  return -(other / _current_side_volume) * test[_i][_qp];
}
