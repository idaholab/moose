//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ImmersedBoundaryMethodTestApp.h"
#include "ImmersedBoundaryMethodApp.h"
#include "Moose.h"
#include "AppFactory.h"
#include "MooseSyntax.h"

InputParameters
ImmersedBoundaryMethodTestApp::validParams()
{
  InputParameters params = ImmersedBoundaryMethodApp::validParams();
  return params;
}

registerKnownLabel("ImmersedBoundaryMethodTestApp");

ImmersedBoundaryMethodTestApp::ImmersedBoundaryMethodTestApp(const InputParameters & parameters)
  : MooseApp(parameters)
{
  ImmersedBoundaryMethodTestApp::registerAll(
      _factory, _action_factory, _syntax, getParam<bool>("allow_test_objects"));
}

ImmersedBoundaryMethodTestApp::~ImmersedBoundaryMethodTestApp() {}

void
ImmersedBoundaryMethodTestApp::registerAll(Factory & f,
                                           ActionFactory & af,
                                           Syntax & s,
                                           bool use_test_objs)
{
  ImmersedBoundaryMethodApp::registerAll(f, af, s);
  if (use_test_objs)
  {
    Registry::registerObjectsTo(f, {"ImmersedBoundaryMethodTestApp"});
    Registry::registerActionsTo(af, {"ImmersedBoundaryMethodTestApp"});
  }
}

void
ImmersedBoundaryMethodTestApp::registerApps()
{
  ImmersedBoundaryMethodApp::registerApps();
  registerApp(ImmersedBoundaryMethodTestApp);
}

/***************************************************************************************************
 *********************** Dynamic Library Entry Points - DO NOT MODIFY ******************************
 **************************************************************************************************/
// External entry point for dynamic application loading
extern "C" void
ImmersedBoundaryMethodTestApp__registerAll(Factory & f, ActionFactory & af, Syntax & s)
{
  ImmersedBoundaryMethodTestApp::registerAll(f, af, s);
}
extern "C" void
ImmersedBoundaryMethodTestApp__registerApps()
{
  ImmersedBoundaryMethodTestApp::registerApps();
}
