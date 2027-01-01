//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SWEFVOutflowBC.h"

registerMooseObject("ShallowWaterApp", SWEFVOutflowBC);

InputParameters
SWEFVOutflowBC::validParams()
{
  InputParameters params = SWEFVFluxBCBase::validParams();
  params.addClassDescription(
      "Transmissive outflow boundary for the shallow water equations, which extrapolates the "
      "state of the boundary cell. The boundary condition acts on the water depth variable and "
      "assembles the mass and all momentum equations.");
  return params;
}

SWEFVOutflowBC::SWEFVOutflowBC(const InputParameters & params) : SWEFVFluxBCBase(params) {}

SWE::State<ADReal>
SWEFVOutflowBC::ghostState(const SWE::State<ADReal> & interior,
                           const ADReal & /*g*/,
                           const RealVectorValue & /*normal*/,
                           const Moose::FaceArg & /*face*/,
                           const Moose::StateArg & /*time*/) const
{
  return interior;
}
