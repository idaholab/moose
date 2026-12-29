//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ADDGKernel.h"

/**
 * Face source that gives each element the volume of its neighbor, and reports an error when the
 * AD and ordinary face quadrature weights differ.
 */
class ADNeighborVolumeSource : public ADDGKernel
{
public:
  static InputParameters validParams();

  ADNeighborVolumeSource(const InputParameters & parameters);

protected:
  ADReal computeQpResidual(Moose::DGResidualType type) override;

  /// AD face quadrature weights
  const MooseArray<ADReal> & _ad_JxW_face;
};
