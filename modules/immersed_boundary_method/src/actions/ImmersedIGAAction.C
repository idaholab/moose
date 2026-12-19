//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ImmersedIGAAction.h"
#include "ImmersedIGA.h"
#include "FEProblemBase.h"
#include "InputParameterWarehouse.h"
#include "MooseApp.h"

registerMooseAction("ImmersedBoundaryMethodApp", ImmersedIGAAction, "setup_immersed_iga");
registerMooseAction("ImmersedBoundaryMethodApp", ImmersedIGAAction, "check_integrity");

InputParameters
ImmersedIGAAction::validParams()
{
  InputParameters params = Action::validParams();
  params += ImmersedIGA::validParams();
  params.addClassDescription("Restricts integration to the physical side of an immersed surface "
                             "using finite cell weighting of the quadrature points.");
  return params;
}

ImmersedIGAAction::ImmersedIGAAction(const InputParameters & params) : Action(params) {}

void
ImmersedIGAAction::act()
{
  if (_current_task == "setup_immersed_iga")
  {
    if (_problem->haveXFEM())
      mooseError("[ImmersedIGA] cannot be combined with another object that modifies quadrature "
                 "weights through the XFEM interface, such as the [XFEM] block.");

    // XFEMInterface reads the problem pointer from its parameters, as in XFEMAction
    const auto & all_params = _app.getInputParameterWarehouse().getInputParameters();
    InputParameters & pars(*(all_params.find(uniqueActionName())->second.get()));
    pars.set<FEProblemBase *>("_fe_problem_base") = _problem.get();
    _problem->initXFEM(std::make_shared<ImmersedIGA>(pars));
  }
  else if (_current_task == "check_integrity")
  {
    // The weighting scales finite element quadrature. Finite volume objects compute their own
    // face and cell measures, so they would integrate the fictitious domain at full weight.
    if (_problem->haveFV())
      mooseError("[ImmersedIGA] supports continuous finite element discretizations only. "
                 "Finite volume variables bypass the finite cell weighting.");
    // On a displaced mesh, AD objects recompute their quadrature weights from the deformed
    // geometry after the finite cell weights are applied, so they would integrate over the
    // fictitious domain as well.
    if (_problem->haveDisplaced() && _problem->haveADObjects())
      mooseError("[ImmersedIGA] does not support automatic differentiation objects on a "
                 "displaced mesh: their quadrature weights would not exclude the fictitious "
                 "domain.");
  }
}
