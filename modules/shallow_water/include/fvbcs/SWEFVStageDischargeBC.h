//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "SWEFVFluxBCBase.h"

/**
 * Open boundary for subcritical flow that prescribes the free surface elevation (stage), the
 * normal discharge per unit width, or both. Quantities that are not prescribed are taken from the
 * boundary cell: with only the stage given, the normal velocity follows from the Riemann invariant
 * of the characteristic that leaves the domain; with only the discharge given, the depth is
 * extrapolated.
 */
class SWEFVStageDischargeBC : public SWEFVFluxBCBase
{
public:
  static InputParameters validParams();
  SWEFVStageDischargeBC(const InputParameters & params);

protected:
  SWE::State<ADReal> ghostState(const SWE::State<ADReal> & interior,
                                const ADReal & g,
                                const RealVectorValue & normal,
                                const Moose::FaceArg & face,
                                const Moose::StateArg & time) const override;

  /// Prescribed free surface elevation h + b, or nullptr if it is not prescribed
  const Moose::Functor<ADReal> * const _stage;
  /// Prescribed discharge per unit width, positive into the domain, or nullptr if not prescribed
  const Moose::Functor<ADReal> * const _discharge;
};
