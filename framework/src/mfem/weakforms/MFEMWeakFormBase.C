//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMWeakFormBase.h"
#include "MFEMProblem.h"

InputParameters
MFEMWeakFormBase::validParams()
{
  InputParameters params = MFEMObject::validParams();
  params.addClassDescription("Base class for MFEM weak forms, which build the EquationSystem "
                             "solved by an MFEM problem operator.");
  params.registerBase("MFEMWeakFormBase");
  params.registerSystemAttributeName("MFEMWeakFormBase");
  params.addParam<std::vector<MFEMBoundaryConditionName>>(
      "bcs", {}, "List of boundary conditions to add to the weak form");
  params.addParam<std::vector<MFEMKernelName>>(
      "kernels", {}, "List of kernels to add to the weak form");
  params.addParam<std::vector<MFEMGlobalScalarKernelName>>(
      "scalar_kernels",
      {},
      "List of global scalar kernels to add to the weak form. Defaults to all global scalar "
      "kernels if 'kernels' is also unset, and must be set if 'kernels' is set and the weak form "
      "involves global scalar variables.");
  params.addParam<std::vector<MFEMConstraintName>>(
      "constraints", {}, "List of constraints to add to the weak form");
  return params;
}

MFEMWeakFormBase::MFEMWeakFormBase(const InputParameters & parameters)
  : MFEMObject(parameters),
    _bc_names(getParam<std::vector<MFEMBoundaryConditionName>>("bcs")),
    _kernel_names(getParam<std::vector<MFEMKernelName>>("kernels")),
    _global_scalar_kernel_names(
        getParam<std::vector<MFEMGlobalScalarKernelName>>("scalar_kernels")),
    _constraint_names(getParam<std::vector<MFEMConstraintName>>("constraints"))
{
}

std::shared_ptr<Moose::MFEM::EquationSystem>
MFEMWeakFormBase::createEquationSystem()
{
  _equation_system = makeEquationSystem();
  initEquationSystem();
  return _equation_system;
}

void
MFEMWeakFormBase::initEquationSystem()
{
  auto & problem_data = getMFEMProblem().getProblemData();
  if (_bc_names.empty()) // default to all BCs added by user
    for (const auto & [bc_name, bc] : problem_data.bcs)
      addBoundaryCondition(bc_name, bc);
  else
    for (const auto & bc_name : _bc_names)
    {
      if (!problem_data.bcs.Has(bc_name))
        paramError(
            "bcs", "No boundary condition named '", bc_name, "' has been added to the problem.");
      addBoundaryCondition(bc_name, problem_data.bcs.GetShared(bc_name));
    }

  if (_kernel_names.empty()) // default to all kernels added by user
    for (const auto & [kernel_name, kernel] : problem_data.kernels)
      addKernel(kernel_name, kernel);
  else
    for (const auto & kernel_name : _kernel_names)
    {
      if (!problem_data.kernels.Has(kernel_name))
        paramError("kernels", "No kernel named '", kernel_name, "' has been added to the problem.");
      addKernel(kernel_name, problem_data.kernels.GetShared(kernel_name));
    }

  // Global scalar kernels define equations, as kernels do, so default to all global scalar kernels
  // added by the user only when the kernels are defaulted too. Otherwise require them to be listed,
  // rather than silently dropping terms from the equations of global scalar variables.
  if (isParamSetByUser("scalar_kernels"))
    for (const auto & kernel_name : _global_scalar_kernel_names)
    {
      if (!problem_data.global_scalar_kernels.Has(kernel_name))
        paramError("scalar_kernels",
                   "No global scalar kernel named '",
                   kernel_name,
                   "' has been added to the problem.");
      addGlobalScalarKernel(kernel_name, problem_data.global_scalar_kernels.GetShared(kernel_name));
    }
  else if (_kernel_names.empty())
    for (const auto & [kernel_name, kernel] : problem_data.global_scalar_kernels)
      addGlobalScalarKernel(kernel_name, kernel);
  else if (problem_data.global_scalar_kernels.size() &&
           _equation_system->HasGlobalScalarVariables())
    paramError("scalar_kernels",
               "The global scalar kernels of a weak form that involves global scalar variables "
               "must be listed when its kernels are.");

  if (_constraint_names.empty()) // default to all constraints added by user
    for (const auto & [constraint_name, constraint] : problem_data.constraints)
      addConstraint(constraint_name, constraint);
  else
    for (const auto & constraint_name : _constraint_names)
    {
      if (!problem_data.constraints.Has(constraint_name))
        paramError("constraints",
                   "No constraint named '",
                   constraint_name,
                   "' has been added to the problem.");
      addConstraint(constraint_name, problem_data.constraints.GetShared(constraint_name));
    }

  if (problem_data.nonlinear_solver)
    _equation_system->SetGradientRequired(problem_data.nonlinear_solver->RequiresGradient());

  _equation_system->SetCoefficientManager(problem_data.coefficients);
  _equation_system->SetGlobalScalarVariables(problem_data.global_scalar_variables,
                                             problem_data.comm);

  // Set up initial conditions
  _equation_system->Init(problem_data.gridfunctions,
                         problem_data.cmplx_gridfunctions,
                         getMFEMProblem().assemblyLevel());
}

#endif
