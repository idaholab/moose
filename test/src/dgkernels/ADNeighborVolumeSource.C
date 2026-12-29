//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ADNeighborVolumeSource.h"
#include "Assembly.h"
#include "ADUtils.h"

registerMooseObject("MooseTestApp", ADNeighborVolumeSource);

InputParameters
ADNeighborVolumeSource::validParams()
{
  InputParameters params = ADDGKernel::validParams();
  params.addClassDescription("Transfers the volume of the neighboring element across each "
                             "interior face and checks that the AD and ordinary face weights "
                             "agree.");
  return params;
}

ADNeighborVolumeSource::ADNeighborVolumeSource(const InputParameters & parameters)
  : ADDGKernel(parameters), _ad_JxW_face(_assembly.adJxWFace())
{
}

ADReal
ADNeighborVolumeSource::computeQpResidual(Moose::DGResidualType type)
{
  if (MetaPhysicL::raw_value(_ad_JxW_face[_qp]) != _JxW[_qp])
    mooseError("The AD and ordinary face weights differ.");
  // Dividing by the face measure makes the integral over the face equal to the other volume.
  const bool element = type == Moose::Element;
  const auto & test = element ? _test : _test_neighbor;
  const Real other = element ? _neighbor_elem_volume : _current_elem_volume;
  return -(other / _current_side_volume) * test[_i][_qp];
}
