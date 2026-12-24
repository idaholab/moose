//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "TestElementQuadratureAction.h"
#include "TestElementQuadrature.h"
#include "FEProblemBase.h"
#include "InputParameterWarehouse.h"
#include "MooseApp.h"

registerMooseAction("MooseTestApp", TestElementQuadratureAction, "add_user_object");

InputParameters
TestElementQuadratureAction::validParams()
{
  InputParameters params = Action::validParams();
  params += TestElementQuadrature::validParams();
  params.addClassDescription("Installs a quadrature modification with closed-form measures.");
  return params;
}

TestElementQuadratureAction::TestElementQuadratureAction(const InputParameters & params)
  : Action(params)
{
}

void
TestElementQuadratureAction::act()
{
  // XFEMInterface reads the problem pointer from its parameters, as in XFEMAction
  const auto & all_params = _app.getInputParameterWarehouse().getInputParameters();
  InputParameters & pars(*(all_params.find(uniqueActionName())->second.get()));
  pars.set<FEProblemBase *>("_fe_problem_base") = _problem.get();
  _problem->initXFEM(std::make_shared<TestElementQuadrature>(pars));
}
