//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SWEFVWallBC.h"

registerMooseObject("ShallowWaterApp", SWEFVWallBC);

InputParameters
SWEFVWallBC::validParams()
{
  InputParameters params = SWEFVFluxBCBase::validParams();
  params.addClassDescription(
      "Impermeable free-slip wall for the shallow water equations. The boundary condition acts on "
      "the water depth variable and assembles the mass and all momentum equations.");
  return params;
}

SWEFVWallBC::SWEFVWallBC(const InputParameters & params) : SWEFVFluxBCBase(params) {}

SWE::State<ADReal>
SWEFVWallBC::ghostState(const SWE::State<ADReal> & interior,
                        const ADReal & /*g*/,
                        const RealVectorValue & normal,
                        const Moose::FaceArg & /*face*/,
                        const Moose::StateArg & /*time*/) const
{
  const ADReal normal_momentum = interior.q * normal;
  return {interior.h, interior.q - 2 * normal_momentum * normal, interior.b};
}
