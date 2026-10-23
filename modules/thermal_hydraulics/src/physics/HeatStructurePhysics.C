//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "HeatStructurePhysics.h"

registerPhysicsBaseTasks("ThermalHydraulicsApp", HeatStructurePhysics);
registerMooseAction("ThermalHydraulicsApp", HeatStructurePhysics, "add_kernel");
registerMooseAction("ThermalHydraulicsApp", HeatStructurePhysics, "add_bc");
registerMooseAction("ThermalHydraulicsApp", HeatStructurePhysics, "add_variables_physics");
registerMooseAction("ThermalHydraulicsApp", HeatStructurePhysics, "add_ics_physics");
registerMooseAction("ThermalHydraulicsApp", HeatStructurePhysics, "add_preconditioning");

InputParameters
HeatStructurePhysics::validParams()
{
  InputParameters params = HeatConductionCG::validParams();
  params.addParam<Real>(
      "scaling_factor_temperature", 1.0, "Scaling factor for the solid temperature variable");
  params.addParam<bool>("second_order", false, "Whether the temperature uses 2nd order elements");
  return params;
}

HeatStructurePhysics::HeatStructurePhysics(const InputParameters & params)
  : HeatConductionCG(params)
{
}

void
HeatStructurePhysics::addSolverVariables()
{
  addSharedSolverVariable(_temperature_name,
                          "LAGRANGE",
                          getParam<bool>("second_order") ? "SECOND" : "FIRST",
                          getParam<Real>("scaling_factor_temperature"));
}

void
HeatStructurePhysics::addInitialConditions()
{
  if (getParam<bool>("initialize_variables_from_mesh_file"))
    return;
  // The initial temperature is not given when the simulation is restarted
  if (!isParamSetByUser("initial_temperature") && _app.isRestarting())
    return;

  const std::string class_name = "FunctionIC";
  InputParameters params = getFactory().getValidParams(class_name);
  params.set<VariableName>("variable") = _temperature_name;
  assignBlocks(params, _blocks);
  params.set<FunctionName>("function") = getParam<FunctionName>("initial_temperature");
  getProblem().addInitialCondition(class_name, prefix() + _temperature_name + "_ic", params);
}
