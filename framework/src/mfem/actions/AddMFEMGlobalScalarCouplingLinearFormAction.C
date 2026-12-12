//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "AddMFEMGlobalScalarCouplingLinearFormAction.h"
#include "MFEMProblem.h"

registerMooseAction("MooseApp",
                    AddMFEMGlobalScalarCouplingLinearFormAction,
                    "add_mfem_global_scalar_coupling_kernel_linear_forms");
registerMooseAction("MooseApp",
                    AddMFEMGlobalScalarCouplingLinearFormAction,
                    "add_mfem_global_scalar_coupling_bc_linear_forms");

InputParameters
AddMFEMGlobalScalarCouplingLinearFormAction::validParams()
{
  InputParameters params = MooseObjectAction::validParams();
  params.addClassDescription(
      "Add the MFEMKernel or MFEMIntegratedBC whose linear form couples the variables of an "
      "MFEMGlobalScalarCouplingKernel or MFEMGlobalScalarCouplingBC.");
  return params;
}

AddMFEMGlobalScalarCouplingLinearFormAction::AddMFEMGlobalScalarCouplingLinearFormAction(
    const InputParameters & parameters)
  : MooseObjectAction(parameters)
{
  // The variable and the block or boundary restriction are taken from the parent object, so setting
  // them here is an error
  if (_moose_object_pars.have_parameter<VariableName>("variable"))
    _moose_object_pars.suppressParameter<VariableName>("variable");
  if (_moose_object_pars.have_parameter<std::vector<SubdomainName>>("block"))
    _moose_object_pars.suppressParameter<std::vector<SubdomainName>>("block");
  if (_moose_object_pars.have_parameter<std::vector<BoundaryName>>("boundary"))
    _moose_object_pars.suppressParameter<std::vector<BoundaryName>>("boundary");
}

void
AddMFEMGlobalScalarCouplingLinearFormAction::act()
{
  if (_problem->feBackend() != Moose::FEBackend::MFEM)
    return;

  std::vector<std::string> elements;
  MooseUtils::tokenize<std::string>(_pars.blockFullpath(), elements);
  const auto & coupling_name = elements[elements.size() - 2];

  auto & mfem_problem = cast_ref<MFEMProblem &>(*_problem);
  if (_current_task == "add_mfem_global_scalar_coupling_kernel_linear_forms")
    mfem_problem.addLinearFormToGlobalScalarCouplingKernel(
        _type, coupling_name, _moose_object_pars);
  else
    mfem_problem.addLinearFormToGlobalScalarCouplingBC(_type, coupling_name, _moose_object_pars);
}

#endif
