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

/// Transfer the neighbor volume as a source across the single interior face of measures.i.
class ImmersedMeasureSource : public ADDGKernel
{
public:
  static InputParameters validParams();
  ImmersedMeasureSource(const InputParameters & parameters);

protected:
  ADReal computeQpResidual(Moose::DGResidualType type) override;
  /// AD face quadrature weights, including the finite cell multipliers
  const MooseArray<ADReal> & _face_weights;
};
