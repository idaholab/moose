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
 * Transmissive (free outflow) boundary. The ghost state is the zero-gradient extrapolation of the
 * boundary cell, so that the Riemann solver lets waves leave the domain.
 */
class SWEFVOutflowBC : public SWEFVFluxBCBase
{
public:
  static InputParameters validParams();
  SWEFVOutflowBC(const InputParameters & params);

protected:
  SWE::State<ADReal> ghostState(const SWE::State<ADReal> & interior,
                                const ADReal & g,
                                const RealVectorValue & normal,
                                const Moose::FaceArg & face,
                                const Moose::StateArg & time) const override;
};
