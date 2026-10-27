//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "HeatStructureCylindricalAC.h"
#include "MooseMesh.h"
#include "MultiMooseEnum.h"

#include <numeric>

// Registered under the classic Component's name ('HeatStructureCylindrical') rather than this
// class's own name; see FlowChannel1PhaseAC.C for why.
registerMooseActionAliased("ThermalHydraulicsApp",
                           HeatStructureCylindricalAC,
                           "HeatStructureCylindrical",
                           "add_mesh_generator");
registerMooseActionAliased("ThermalHydraulicsApp",
                           HeatStructureCylindricalAC,
                           "HeatStructureCylindrical",
                           "init_component_physics");
registerMooseActionAliased("ThermalHydraulicsApp",
                           HeatStructureCylindricalAC,
                           "HeatStructureCylindrical",
                           "add_material");
registerMooseActionAliased("ThermalHydraulicsApp",
                           HeatStructureCylindricalAC,
                           "HeatStructureCylindrical",
                           "setup_component");
registerMooseActionAliased("ThermalHydraulicsApp",
                           HeatStructureCylindricalAC,
                           "HeatStructureCylindrical",
                           "check_integrity");
registerMooseActionAliased("ThermalHydraulicsApp",
                           HeatStructureCylindricalAC,
                           "HeatStructureCylindrical",
                           "add_functor_material");
registerMooseActionAliased("ThermalHydraulicsApp",
                           HeatStructureCylindricalAC,
                           "HeatStructureCylindrical",
                           "add_postprocessor");
registerMooseActionAliased("ThermalHydraulicsApp",
                           HeatStructureCylindricalAC,
                           "HeatStructureCylindrical",
                           "add_convergence");
registerActionComponentAliased("ThermalHydraulicsApp",
                               HeatStructureCylindricalAC,
                               "HeatStructureCylindrical");

InputParameters
HeatStructureCylindricalAC::validParams()
{
  InputParameters params = HeatStructure2DAC::validParams();
  params.addParam<Real>("inner_radius", 0., "Inner radius of the heat structure [m]");
  params.addClassDescription("Cylindrical heat structure.");
  return params;
}

HeatStructureCylindricalAC::HeatStructureCylindricalAC(const InputParameters & params)
  : ActionComponent(params),
    HeatStructure2DAC(params),
    _inner_radius(getParam<Real>("inner_radius"))
{
  addRequiredTask("setup_component");
}

Real
HeatStructureCylindricalAC::getUnitPerimeter(ExteriorBoundaryType side) const
{
  switch (side)
  {
    case ExteriorBoundaryType::INNER:
      return 2 * libMesh::pi * _inner_radius;
    case ExteriorBoundaryType::OUTER:
      return 2 * libMesh::pi *
             (_inner_radius + std::accumulate(_widths.begin(), _widths.end(), 0.0));
    case ExteriorBoundaryType::START:
    case ExteriorBoundaryType::END:
      return std::numeric_limits<Real>::quiet_NaN();
  }
  mooseError(name(), ": Unknown exterior boundary type.");
}

Real
HeatStructureCylindricalAC::computeRadialBoundaryArea(Real length, Real y) const
{
  return length * 2 * libMesh::pi * (_inner_radius + y);
}

Real
HeatStructureCylindricalAC::computeAxialBoundaryArea(Real y_min, Real y_max) const
{
  return libMesh::pi * (std::pow(_inner_radius + y_max, 2) - std::pow(_inner_radius + y_min, 2));
}

void
HeatStructureCylindricalAC::setupComponent()
{
  _awh.getMesh()->setCoordSystem(_blocks, MultiMooseEnum("XYZ RZ", "RZ"));
  _awh.getMesh()->setGeneralAxisymmetricCoordAxes(
      _blocks, std::vector(_blocks.size(), std::make_pair(translation(), direction())));
}
