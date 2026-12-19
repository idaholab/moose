//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ImmersedBoundaryMethodApp.h"
#include "Moose.h"
#include "AppFactory.h"
#include "MooseSyntax.h"

InputParameters
ImmersedBoundaryMethodApp::validParams()
{
  InputParameters params = MooseApp::validParams();
  params.set<bool>("automatic_automatic_scaling") = false;
  params.set<bool>("use_legacy_material_output") = false;
  params.set<bool>("use_legacy_initial_residual_evaluation_behavior") = false;
  return params;
}

ImmersedBoundaryMethodApp::ImmersedBoundaryMethodApp(const InputParameters & parameters)
  : MooseApp(parameters)
{
  ImmersedBoundaryMethodApp::registerAll(_factory, _action_factory, _syntax);
}

ImmersedBoundaryMethodApp::~ImmersedBoundaryMethodApp() {}

void
ImmersedBoundaryMethodApp::registerAll(Factory & f, ActionFactory & af, Syntax & syntax)
{
  Registry::registerObjectsTo(f, {"ImmersedBoundaryMethodApp"});
  Registry::registerActionsTo(af, {"ImmersedBoundaryMethodApp"});
  registerKnownLabel("ImmersedBoundaryMethodApp");

  // The finite cell weighting needs the in-out test user object to exist
  registerTask("setup_immersed_iga", false);
  syntax.addDependency("setup_immersed_iga", "add_user_object");
  registerSyntax("ImmersedIGAAction", "ImmersedIGA");
  registerSyntax("ImmersedFlowWallAction", "ImmersedFlowWall/*");
}

void
ImmersedBoundaryMethodApp::registerApps()
{
  registerApp(ImmersedBoundaryMethodApp);
}

/***************************************************************************************************
 *********************** Dynamic Library Entry Points - DO NOT MODIFY ******************************
 **************************************************************************************************/
extern "C" void
ImmersedBoundaryMethodApp__registerAll(Factory & f, ActionFactory & af, Syntax & s)
{
  ImmersedBoundaryMethodApp::registerAll(f, af, s);
}
extern "C" void
ImmersedBoundaryMethodApp__registerApps()
{
  ImmersedBoundaryMethodApp::registerApps();
}
