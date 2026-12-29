//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ImmersedINSPressureTraction.h"
#include "ImmersedINSWall.h"

registerMooseObject("ImmersedBoundaryMethodApp", ImmersedINSPressureTraction);

InputParameters
ImmersedINSPressureTraction::validParams()
{
  auto params = ImmersedSurfaceKernelBase::validParams();
  params.addClassDescription("Adds the immersed pressure traction on the momentum test function "
                             "when the volume pressure is integrated by parts.");
  params.addRequiredCoupledVar("pressure", "Incompressible pressure.");
  const auto wall = ImmersedINSWall::validParams();
  params.transferParam<MooseEnum>(wall, "component", "", "Momentum component.");
  params.transferParam<Real>(wall, "outside_factor");
  return params;
}

ImmersedINSPressureTraction::ImmersedINSPressureTraction(const InputParameters & parameters)
  : ImmersedSurfaceKernelBase(parameters),
    _pressure(adCoupledValue("pressure")),
    _component(getParam<MooseEnum>("component"))
{
}

void
ImmersedINSPressureTraction::initialSetup()
{
  ImmersedSurfaceKernelBase::initialSetup();
  _jump = interfaceContrast();
}

ADReal
ImmersedINSPressureTraction::computeQpResidual()
{
  return _test[_i][_qp] * (_jump * surfaceRule().weighted_normal(_component)) * _pressure[_qp];
}
