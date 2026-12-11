//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMProblem.h"
#include "MFEMVariable.h"
#include "MFEMGlobalScalarVariable.h"
#include "MFEMGlobalScalarKernel.h"
#include "MFEMGlobalScalarCouplingKernel.h"
#include "MFEMGlobalScalarCouplingBC.h"
#include "MFEMIndicator.h"
#include "MFEMSubMesh.h"
#include "MFEMFunctorMaterial.h"
#include "MFEMExecutedObject.h"
#include "MFEMVectorUtils.h"
#include "MFEMFESpaceHierarchy.h"
#include "Postprocessor.h"
#include "VectorPostprocessor.h"
#include "MFEMNonlinearSolverBase.h"
#include "MFEMConstraint.h"
#include "DependencyResolver.h"
#include "MooseUtils.h"
#include "DataIO.h"
#include "ComplexEquationSystemProblemOperator.h"
#include "TimeDependentEquationSystemProblemOperator.h"

#include "libmesh/string_to_enum.h"

#include <vector>
#include <algorithm>
#include <map>
#include <deque>
#include <sstream>

registerMooseObject("MooseApp", MFEMProblem);

namespace
{
std::vector<MFEMSolverName>
getMFEMSolverDependencies(const InputParameters & parameters)
{
  std::vector<MFEMSolverName> dependencies;

  for (const auto & [param_name, _] : parameters)
  {
    if (parameters.isPrivate(param_name))
      continue;

    if (auto * name = parameters.queryParam<MFEMSolverName>(param_name))
      dependencies.push_back(*name);
    else if (auto * names = parameters.queryParam<std::vector<MFEMSolverName>>(param_name))
      dependencies.insert(dependencies.end(), names->begin(), names->end());
  }

  return dependencies;
}
}

InputParameters
MFEMProblem::validParams()
{
  InputParameters params = ExternalProblem::validParams();
  params.addClassDescription("Problem type for building and solving the finite element problem "
                             "using the MFEM finite element library.");
  MooseEnum numeric_types("real complex", "real");
  params.addParam<MooseEnum>("numeric_type", numeric_types, "Number type used for the problem");

  return params;
}

MFEMProblem::MFEMProblem(const InputParameters & params)
  : ExternalProblem(params),
    _num_type{static_cast<int>(getParam<MooseEnum>("numeric_type"))},
    _solution_state_data(declareRestartableDataWithContext<Moose::MFEM::SolutionState>(
        "mfem_solution_state", &_problem_data))
{
  // Initialize a dummy PETSc hypre PC to consume options such as -hypre_umpire_device_pool_size.
  {
    PC pc;
    PetscCallAbort(PETSC_COMM_WORLD, PCCreate(PETSC_COMM_SELF, &pc));
    PetscCallAbort(PETSC_COMM_WORLD, PCSetType(pc, PCHYPRE));
    PetscCallAbort(PETSC_COMM_WORLD, PCDestroy(&pc));
  }
  // Initialize Hypre for all MFEM problems.
  mfem::Hypre::Init();
  setMesh();
}

void
MFEMProblem::initialSetup()
{
  ExternalProblem::initialSetup();

  std::vector<MFEMExecutedObject *> objects;
  theWarehouse()
      .query()
      .condition<AttribSystem>("MFEMExecutedObject")
      .condition<AttribThread>(0)
      .queryInto(objects);
  for (auto * const object : objects)
    object->initialSetup();
}

void
MFEMProblem::execute(const ExecFlagType & exec_type)
{
  setCurrentExecuteOnFlag(exec_type);
  executeMFEMObjects(exec_type);

  ExternalProblem::execute(exec_type);
}

void
MFEMProblem::setMesh()
{
  auto pmesh = mesh().getMFEMParMeshPtr();
  getProblemData().pmesh = pmesh;
  getProblemData().comm = pmesh->GetComm();
  getProblemData().global_scalar_variables.SetComm(pmesh->GetComm());
  getProblemData().num_procs = pmesh->GetNRanks();
  getProblemData().myid = pmesh->GetMyRank();
}

void
MFEMProblem::addIndicator(const std::string & indicator_type,
                          const std::string & name,
                          InputParameters & parameters)
{
  auto estimator = addObject<MFEMIndicator>(indicator_type, name, parameters).front();

  // construct the estimator itself
  estimator->createEstimator();
}

void
MFEMProblem::addMarker(const std::string & marker_type,
                       const std::string & name,
                       InputParameters & parameters)
{
  getProblemData().refiner = addObject<MFEMRefinementMarker>(marker_type, name, parameters).front();
}

void
MFEMProblem::addMFEMSolver(const std::string & solver_type,
                           const std::string & name,
                           InputParameters & parameters)
{
  mooseAssert(!_mfem_solver_definitions.count(name), "Multiple MFEM solvers named '" + name + "'.");
  _mfem_solver_definitions.emplace(name, MFEMSolverDefinition{solver_type, &parameters});
}

void
MFEMProblem::resolveMFEMSolvers()
{
  if (_mfem_solver_definitions.empty())
    return;

  DependencyResolver<std::string> resolver;

  for (auto & [solver_name, definition] : _mfem_solver_definitions)
  {
    const auto dependencies = getMFEMSolverDependencies(*definition.parameters);
    if (dependencies.empty())
      resolver.addNode(solver_name);

    for (const auto & dependency_name : dependencies)
    {
      auto dependency_it = _mfem_solver_definitions.find(dependency_name);
      if (dependency_it == _mfem_solver_definitions.end())
        mooseError("MFEM solver '",
                   solver_name,
                   "' references MFEM solver '",
                   dependency_name,
                   "', but no solver with that name was provided in the [Solvers] block.");

      dependency_it->second.referenced = true;
      resolver.addEdge(dependency_name, solver_name);
    }
  }

  const std::vector<std::string> * sorted_solver_names = nullptr;
  try
  {
    sorted_solver_names = &resolver.getSortedValues();
  }
  catch (CyclicDependencyException<std::string> & e)
  {
    mooseError("Cyclic MFEM solver dependency detected: ",
               MooseUtils::join(e.getCyclicDependencies(), " <- "));
  }

  auto & problem_data = getProblemData();
  mooseAssert(!problem_data.jacobian_solver, "MFEM linear solver driver already assigned");
  mooseAssert(!problem_data.nonlinear_solver, "MFEM nonlinear solver driver already assigned");

  for (const auto & solver_name : *sorted_solver_names)
  {
    auto & definition = libmesh_map_find(_mfem_solver_definitions, solver_name);
    auto solver =
        addObject<Moose::MFEM::SolverBase>(definition.type, solver_name, *definition.parameters)
            .front();

    if (definition.referenced)
      continue;

    if (auto linear_solver = std::dynamic_pointer_cast<Moose::MFEM::LinearSolverBase>(solver))
    {
      if (problem_data.jacobian_solver)
        mooseError("Multiple MFEM linear solver drivers provided. '",
                   problem_data.jacobian_solver->name(),
                   "' and '",
                   linear_solver->name(),
                   "' are not referenced by another MFEM solver.");
      problem_data.jacobian_solver = linear_solver;
    }
    else if (auto nonlinear_solver =
                 std::dynamic_pointer_cast<Moose::MFEM::NonlinearSolverBase>(solver))
    {
      if (problem_data.nonlinear_solver)
        mooseError("Multiple MFEM nonlinear solver drivers provided. '",
                   problem_data.nonlinear_solver->name(),
                   "' and '",
                   nonlinear_solver->name(),
                   "' are not referenced by another MFEM solver.");
      problem_data.nonlinear_solver = nonlinear_solver;
    }
    else
      mooseError("Unsupported MFEM solver object type '",
                 solver->type(),
                 "' for solver '",
                 solver->name(),
                 "'.");
  }

  _mfem_solver_definitions.clear();
}

void
MFEMProblem::addBoundaryCondition(const std::string & bc_name,
                                  const std::string & name,
                                  InputParameters & parameters)
{
  auto bc = addObject<MFEMBoundaryCondition>(bc_name, name, parameters).front();
  _problem_data.bcs.Register(name, bc);
}

void
MFEMProblem::addMaterial(const std::string &, const std::string &, InputParameters &)
{
  mooseError(
      "MFEM materials must be added through the 'FunctorMaterials' block and not 'Materials'");
}

void
MFEMProblem::addFunctorMaterial(const std::string & material_name,
                                const std::string & name,
                                InputParameters & parameters)
{
  addObject<MFEMFunctorMaterial>(material_name, name, parameters);
}

void
MFEMProblem::addFESpace(const std::string & type,
                        const std::string & name,
                        InputParameters & parameters)
{
  if (getProblemData().fespace_hierarchies.Has(name))
    mooseError("Cannot add FESpace '",
               name,
               "': an MFEMFESpaceHierarchy with the same name already exists. "
               "FESpaces and FESpaceHierarchies share the fespaces namespace.");

  auto & mfem_fespace = *addObject<MFEMFESpace>(type, name, parameters).front();

  // Register fespace and associated fe collection.
  getProblemData().fecs.Register(name, mfem_fespace.getFEC());
  getProblemData().fespaces.Register(name, mfem_fespace.getFESpace());
}

void
MFEMProblem::addFESpaceHierarchy(const std::string & type,
                                 const std::string & name,
                                 InputParameters & parameters)
{
  if (getProblemData().fespaces.Has(name))
    mooseError("Cannot add MFEMFESpaceHierarchy '",
               name,
               "': a FESpace with the same name already exists. "
               "FESpaces and FESpaceHierarchies share the fespaces namespace.");

  auto hierarchy_obj = addObject<MFEMFESpaceHierarchy>(type, name, parameters).front();
  auto hierarchy_shared = hierarchy_obj->getHierarchyShared();
  // Register the hierarchy for co-ownership by solvers.
  getProblemData().fespace_hierarchies.Register(name, hierarchy_shared);
  // Register the finest-level FESpace in fespaces under the hierarchy name so that
  // variables can say `fespace = <hierarchy_name>` without a separate FESpace definition.
  // The aliasing shared_ptr keeps the hierarchy alive as long as this entry lives.
  auto finest = std::shared_ptr<mfem::ParFiniteElementSpace>(
      hierarchy_shared, &hierarchy_obj->getHierarchy().GetFinestFESpace());
  getProblemData().fespaces.Register(name, finest);
}

void
MFEMProblem::validateVariableNumericType(const std::string & var_type,
                                         const std::string & var_name) const
{
  const bool variable_is_complex = var_type == "MFEMComplexVariable";
  const bool problem_is_complex = _num_type == NumericType::COMPLEX;
  if (variable_is_complex != problem_is_complex)
    paramError("numeric_type",
               "The problem numeric type does not match primary MFEM variable '",
               var_name,
               "', which is ",
               variable_is_complex ? "complex." : "real.");
}

void
MFEMProblem::addVariable(const std::string & var_type,
                         const std::string & var_name,
                         InputParameters & parameters)
{
  validateVariableNumericType(var_type, var_name);
  const bool is_global_scalar = isGlobalScalarVariable(parameters);
  if (is_global_scalar)
    addGlobalScalarVariable(var_type, var_name, parameters);
  else
    addGridFunction(var_type, var_name, parameters);
  // MOOSE variables store DoFs for the trial variable and its time derivatives up to second order;
  // MFEM GridFunctions and global scalar variables store data for only one set of DoFs each, so we
  // must add additional ones for time derivatives.
  if (isTransient())
  {
    const auto time_derivative_var_name =
        getMFEMObject<MFEMVariableBase>("MooseVariableBase", var_name).getTimeDerivativeName();
    getProblemData().time_derivative_map.addTimeDerivativeAssociation(var_name,
                                                                      time_derivative_var_name);
    if (is_global_scalar)
      addGlobalScalarVariable(var_type, time_derivative_var_name, parameters);
    else
      addGridFunction(var_type, time_derivative_var_name, parameters);
  }
}

bool
MFEMProblem::isGlobalScalarVariable(const InputParameters & parameters)
{
  return parameters.get<MooseEnum>("family") == "SCALAR";
}

mfem::Vector &
MFEMProblem::getGlobalScalarVariableValue(const std::string & name)
{
  return _problem_data.global_scalar_variables.GetRef(name);
}

void
MFEMProblem::addGlobalScalarVariable(const std::string & var_type,
                                     const std::string & var_name,
                                     InputParameters & parameters)
{
  if (var_type != "MooseVariableScalar")
    addObject<MFEMGlobalScalarVariable>(var_type, var_name, parameters);
  else
  {
    // Add the MFEM global scalar variable indirectly from a MOOSE SCALAR variable
    InputParameters global_scalar_variable_params =
        _factory.getValidParams("MFEMGlobalScalarVariable");
    global_scalar_variable_params.set<MooseEnum>("order") = parameters.get<MooseEnum>("order");
    addObject<MFEMGlobalScalarVariable>(
        "MFEMGlobalScalarVariable", var_name, global_scalar_variable_params);
  }

  getProblemData().global_scalar_variables.Register(
      var_name, getMFEMObject<MFEMGlobalScalarVariable>("MooseVariableBase", var_name).getValue());
}

void
MFEMProblem::addGridFunction(const std::string & var_type,
                             const std::string & var_name,
                             InputParameters & parameters)
{

  if (var_type == "MFEMVariable" || var_type == "MFEMComplexVariable")
  {
    // Add MFEM variable directly.
    if (var_type == "MFEMComplexVariable")
      addObject<MFEMComplexVariable>(var_type, var_name, parameters);
    else
      addObject<MFEMVariable>(var_type, var_name, parameters);
  }
  else
  {
    // Add MOOSE variable.
    ExternalProblem::addVariable(var_type, var_name, parameters);

    // Add MFEM variable indirectly ("gridfunction").
    InputParameters mfem_variable_params = addMFEMFESpaceFromMOOSEVariable(parameters);
    addObject<MFEMVariable>("MFEMVariable", var_name, mfem_variable_params);
  }

  // Register gridfunction.
  if (var_type == "MFEMComplexVariable")
  {
    MFEMComplexVariable & mfem_variable =
        getMFEMObject<MFEMComplexVariable>("MooseVariableBase", var_name);
    getProblemData().cmplx_gridfunctions.Register(var_name, mfem_variable.getComplexGridFunction());
    mfem_variable.declareCoefficients();
  }
  else // must be real, but may have been set up indirectly from a MOOSE variable
  {
    MFEMVariable & mfem_variable = getMFEMObject<MFEMVariable>("MooseVariableBase", var_name);
    getProblemData().gridfunctions.Register(var_name, mfem_variable.getGridFunction());
    mfem_variable.declareCoefficients();
  }
}

void
MFEMProblem::addAuxVariable(const std::string & var_type,
                            const std::string & var_name,
                            InputParameters & parameters)
{
  if (isGlobalScalarVariable(parameters))
    mooseError("MFEM global scalar variable '",
               var_name,
               "' cannot be an auxiliary variable. Add it to the Variables block instead.");

  // We handle MFEM AuxVariables just like MFEM Variables, except
  // we do not add additional GridFunctions for time derivatives.
  addGridFunction(var_type, var_name, parameters);
}

void
MFEMProblem::addAuxKernel(const std::string & kernel_name,
                          const std::string & name,
                          InputParameters & parameters)
{
  addObject<MFEMExecutedObject>(kernel_name, name, parameters);
}

void
MFEMProblem::addConstraint(const std::string & constraint_name,
                           const std::string & name,
                           InputParameters & parameters)
{
  auto constraint = addObject<MFEMConstraint>(constraint_name, name, parameters).front();
  _problem_data.constraints.Register(name, constraint);
}

void
MFEMProblem::addKernel(const std::string & kernel_name,
                       const std::string & name,
                       InputParameters & parameters)
{
  auto kernel = addObject<MFEMKernel>(kernel_name, name, parameters).front();
  _problem_data.kernels.Register(name, kernel);
}

void
MFEMProblem::addScalarKernel(const std::string & kernel_name,
                             const std::string & name,
                             InputParameters & parameters)
{
  auto kernel = addObject<MFEMGlobalScalarKernel>(kernel_name, name, parameters).front();
  _problem_data.global_scalar_kernels.Register(name, kernel);
}

void
MFEMProblem::addRealComponentToKernel(const std::string & kernel_name,
                                      const std::string & name,
                                      InputParameters & parameters)
{
  auto parent_ptr = std::dynamic_pointer_cast<MFEMComplexKernel>(
      getMFEMObject<MFEMComplexKernel>("Kernel", name).getSharedPtr());
  parameters.set<VariableName>("variable") = parent_ptr->getParam<VariableName>("variable");
  auto kernel_ptr = addObject<MFEMKernel>(kernel_name, name + "_real", parameters).front();
  parent_ptr->setRealKernel(kernel_ptr);
}

void
MFEMProblem::addImagComponentToKernel(const std::string & kernel_name,
                                      const std::string & name,
                                      InputParameters & parameters)
{
  auto parent_ptr = std::dynamic_pointer_cast<MFEMComplexKernel>(
      getMFEMObject<MFEMComplexKernel>("Kernel", name).getSharedPtr());
  parameters.set<VariableName>("variable") = parent_ptr->getParam<VariableName>("variable");
  auto kernel_ptr = addObject<MFEMKernel>(kernel_name, name + "_imag", parameters).front();
  parent_ptr->setImagKernel(kernel_ptr);
}

void
MFEMProblem::addRealComponentToBC(const std::string & kernel_name,
                                  const std::string & name,
                                  InputParameters & parameters)
{
  auto parent_ptr = std::dynamic_pointer_cast<MFEMComplexIntegratedBC>(
      getMFEMObject<MFEMComplexIntegratedBC>("BoundaryCondition", name).getSharedPtr());
  parameters.set<VariableName>("variable") = parent_ptr->getParam<VariableName>("variable");
  parameters.set<std::vector<BoundaryName>>("boundary") =
      parent_ptr->getParam<std::vector<BoundaryName>>("boundary");
  auto bc_ptr = std::dynamic_pointer_cast<MFEMIntegratedBC>(
      addObject<MFEMBoundaryCondition>(kernel_name, name + "_real", parameters).front());
  parent_ptr->setRealBC(bc_ptr);
}

void
MFEMProblem::addImagComponentToBC(const std::string & kernel_name,
                                  const std::string & name,
                                  InputParameters & parameters)
{
  auto parent_ptr = std::dynamic_pointer_cast<MFEMComplexIntegratedBC>(
      getMFEMObject<MFEMComplexIntegratedBC>("BoundaryCondition", name).getSharedPtr());
  parameters.set<VariableName>("variable") = parent_ptr->getParam<VariableName>("variable");
  parameters.set<std::vector<BoundaryName>>("boundary") =
      parent_ptr->getParam<std::vector<BoundaryName>>("boundary");
  auto bc_ptr = std::dynamic_pointer_cast<MFEMIntegratedBC>(
      addObject<MFEMBoundaryCondition>(kernel_name, name + "_imag", parameters).front());
  parent_ptr->setImagBC(bc_ptr);
}

void
MFEMProblem::addLinearFormToCouplingKernel(const std::string & kernel_name,
                                           const std::string & coupling_name,
                                           InputParameters & parameters)
{
  auto * const coupling =
      dynamic_cast<MFEMGlobalScalarCouplingKernel *>(_problem_data.kernels.Get(coupling_name));
  if (!coupling)
    mooseError("Kernel '",
               coupling_name,
               "' has a 'LinearForm' sub-block, so must be an MFEMGlobalScalarCouplingKernel.");
  // The linear form is on the space of the field variable, whichever equation it contributes to
  parameters.set<VariableName>("variable") = coupling->getFieldVariableName();
  coupling->setLinearForm(
      addObject<MFEMKernel>(kernel_name, coupling_name + "_linear_form", parameters).front());
}

void
MFEMProblem::addLinearFormToCouplingBC(const std::string & bc_name,
                                       const std::string & coupling_name,
                                       InputParameters & parameters)
{
  auto * const coupling =
      dynamic_cast<MFEMGlobalScalarCouplingBC *>(_problem_data.bcs.Get(coupling_name));
  if (!coupling)
    mooseError("Boundary condition '",
               coupling_name,
               "' has a 'LinearForm' sub-block, so must be an MFEMGlobalScalarCouplingBC.");
  // The linear form is on the space of the field variable, whichever equation it contributes to
  parameters.set<VariableName>("variable") = coupling->getFieldVariableName();
  coupling->setLinearForm(
      addObject<MFEMIntegratedBC>(bc_name, coupling_name + "_linear_form", parameters).front());
}

void
MFEMProblem::addWeakForm(const std::string & weak_form_name,
                         const std::string & name,
                         InputParameters & parameters)
{
  addObject<MFEMWeakFormBase>(weak_form_name, name, parameters);
}

std::shared_ptr<MFEMWeakFormBase>
MFEMProblem::addDefaultWeakForm()
{
  const std::string name("__DefaultWeakForm");
  std::string type;
  if (isTransient())
    type = "MFEMTimeDependentWeakForm";
  else if (getNumericType() == MFEMProblem::NumericType::REAL)
    type = "MFEMWeakForm";
  else if (getNumericType() == MFEMProblem::NumericType::COMPLEX)
    type = "MFEMComplexWeakForm";
  else
    mooseError("Unknown numeric type. "
               "Please set the Problem numeric type to either 'real' or 'complex'.");

  InputParameters parameters = _factory.getValidParams(type);
  return addObject<MFEMWeakFormBase>(type, name, parameters).front();
}

void
MFEMProblem::setEquationSystems()
{
  std::vector<MFEMWeakFormBase *> weak_forms;
  theWarehouse().query().condition<AttribSystem>("MFEMWeakFormBase").queryInto(weak_forms);

  // Add a default MFEMWeakForm if none has been added by the user.
  if (weak_forms.empty())
    weak_forms.push_back(addDefaultWeakForm().get());

  for (auto & weak_form : weak_forms)
    _problem_data.eqn_systems.Register(weak_form->name(), weak_form->createEquationSystem());
}

std::shared_ptr<Moose::MFEM::EquationSystem>
MFEMProblem::getEquationSystem(const std::string & weak_form_name) const
{
  const auto & eqn_systems = getProblemData().eqn_systems;

  if (!weak_form_name.empty())
    return eqn_systems.GetShared(weak_form_name);

  mooseAssert(eqn_systems.size() != 0, "No equation systems have been built for this problem");

  if (eqn_systems.size() > 1)
    mooseError("This problem has ",
               eqn_systems.size(),
               " equation systems, so the one to use cannot be inferred. Set the 'weak_form' "
               "parameter to name the weak form whose equation system should be used.");

  return eqn_systems.begin()->second;
}

void
MFEMProblem::addProblemComposer(const std::string & composer_type,
                                const std::string & name,
                                InputParameters & parameters)
{
  _problem_composer = addObject<MFEMProblemComposer>(composer_type, name, parameters).front();
}

std::shared_ptr<MFEMProblemComposer>
MFEMProblem::addDefaultProblemComposer()
{
  const std::string name = "__DefaultWeakFormProblemComposer";
  std::string type;
  if (isTransient())
    type = "MFEMTimeDependentWeakFormProblemComposer";
  else if (getNumericType() == MFEMProblem::NumericType::REAL)
    type = "MFEMWeakFormProblemComposer";
  else if (getNumericType() == MFEMProblem::NumericType::COMPLEX)
    type = "MFEMComplexWeakFormProblemComposer";
  else
    mooseError("Unknown numeric type. "
               "Please set the Problem numeric type to either 'real' or 'complex'.");

  InputParameters params = _factory.getValidParams(type);
  return addObject<MFEMProblemComposer>(type, name, params).front();
}

void
MFEMProblem::setProblemOperators()
{
  std::vector<MFEMProblemComposer *> problem_composers;
  theWarehouse()
      .query()
      .condition<AttribSystem>("MFEMProblemComposer")
      .queryInto(problem_composers);

  // Add a default MFEMProblemComposer if none has been added by the user.
  if (problem_composers.empty())
    problem_composers.push_back(addDefaultProblemComposer().get());

  for (auto & problem_composer : problem_composers)
    _problem_operators.push_back(problem_composer->createProblemOperator(*this));

  for (const auto & problem_operator : getProblemOperators())
    problem_operator->Init();
}

std::vector<std::shared_ptr<Moose::MFEM::ProblemOperatorBase>> &
MFEMProblem::getProblemOperators()
{
  return _problem_operators;
}

int
vectorFunctionDim(const std::string & type, const InputParameters & parameters)
{
  if (parameters.isParamSetByUser("expression_z"))
    return 3;
  if (parameters.isParamSetByUser("expression_y") || type == "LevelSetOlssonVortex")
    return 2;
  if (parameters.isParamSetByUser("expression_x"))
    return 1;

  return 3;
}

const std::vector<std::string> SCALAR_FUNCS = {"Axisymmetric2D3DSolutionFunction",
                                               "BicubicSplineFunction",
                                               "CoarsenedPiecewiseLinear",
                                               "CompositeFunction",
                                               "ConstantFunction",
                                               "ImageFunction",
                                               "ParsedFunction",
                                               "ParsedGradFunction",
                                               "PeriodicFunction",
                                               "PiecewiseBilinear",
                                               "PiecewiseConstant",
                                               "PiecewiseConstantFromCSV",
                                               "PiecewiseLinear",
                                               "PiecewiseLinearFromVectorPostprocessor",
                                               "PiecewiseMultiInterpolation",
                                               "PiecewiseMulticonstant",
                                               "SolutionFunction",
                                               "SplineFunction",
                                               "FunctionSeries",
                                               "LevelSetOlssonBubble",
                                               "LevelSetOlssonPlane",
                                               "NearestReporterCoordinatesFunction",
                                               "ParameterMeshFunction",
                                               "ParsedOptimizationFunction",
                                               "FourierNoise",
                                               "MovingPlanarFront",
                                               "MultiControlDrumFunction",
                                               "Grad2ParsedFunction",
                                               "GradParsedFunction",
                                               "ScaledAbsDifferenceDRLRewardFunction",
                                               "CircularAreaHydraulicDiameterFunction",
                                               "CosineHumpFunction",
                                               "CosineTransitionFunction",
                                               "CubicTransitionFunction",
                                               "GeneralizedCircumference",
                                               "PiecewiseFunction",
                                               "TimeRampFunction"},
                               VECTOR_FUNCS = {"ParsedVectorFunction", "LevelSetOlssonVortex"},
                               MFEM_FUNCS = {"MFEMParsedFunction",
                                             "MFEMMatrixCoefficientFunction",
                                             "MFEMCoordinateTransformations",
                                             "MFEMScalarQuadratureFunction",
                                             "MFEMVectorQuadratureFunction"};

void
MFEMProblem::addFunction(const std::string & type,
                         const std::string & name,
                         InputParameters & parameters)
{
  // Add function to the warehouse, while avoiding the threading logic in FEProblemBase::addFunction
  std::shared_ptr<Function> function;
  {
    parallel_object_only();

    parameters.set<SubProblem *>("_subproblem") = this;

    function = _factory.create<Function>(type, name, parameters);
    logAdd("Function", name, type, parameters);
    _functions.addObject(function);
  }

  // Use the function directly rather than through getFunction(), which calls this method while
  // holding a non-recursive lock to build functions given as numbers or parsed expressions
  auto & func = *function;

  // Functions given as numbers are only built once an object uses them, by which time another
  // object may have used the same number as a coefficient, and so declared it
  if (MooseUtils::parsesToReal(name) &&
      getCoefficients().scalarPropertyIsDefined(name, /*block=*/""))
    return;

  // FIXME: Do we want to have optimised versions for when functions
  // are only of space or only of time.
  if (std::find(SCALAR_FUNCS.begin(), SCALAR_FUNCS.end(), type) != SCALAR_FUNCS.end())
  {
    getCoefficients().declareScalar<mfem::FunctionCoefficient>(
        name,
        [&func](const mfem::Vector & p, mfem::real_t t) -> mfem::real_t
        { return func.value(t, Moose::MFEM::libMeshPointFromMFEMVector(p)); });
  }
  else if (std::find(VECTOR_FUNCS.begin(), VECTOR_FUNCS.end(), type) != VECTOR_FUNCS.end())
  {
    int dim = vectorFunctionDim(type, parameters);
    getCoefficients().declareVector<mfem::VectorFunctionCoefficient>(
        name,
        dim,
        [&func, dim](const mfem::Vector & p, mfem::real_t t, mfem::Vector & u)
        {
          libMesh::RealVectorValue vector_value =
              func.vectorValue(t, Moose::MFEM::libMeshPointFromMFEMVector(p));
          for (int i = 0; i < dim; i++)
          {
            u[i] = vector_value(i);
          }
        });
  }
  else if (std::find(MFEM_FUNCS.begin(), MFEM_FUNCS.end(), type) != MFEM_FUNCS.end())
  {
  }
  else
    mooseWarning("Could not identify function ", type, "; no MFEM coefficient object created.");
}

void
MFEMProblem::addPostprocessor(const std::string & type,
                              const std::string & name,
                              InputParameters & parameters)
{
  if (parameters.getSystemAttributeName() == "MFEMExecutedObject")
  {
    checkUserObjectNameCollision(name, "Postprocessor");
    addObject<MFEMExecutedObject>(type, name, parameters);
  }
  else
    ExternalProblem::addPostprocessor(type, name, parameters);

  // Make the postprocessor value available as a spatially uniform scalar coefficient. This is done
  // for postprocessors of all types so that values calculated elsewhere and transferred in, such
  // as from a subapp, may also be used to build coefficients.
  const PostprocessorValue & val = getPostprocessorValueByName(name);
  getCoefficients().declareScalar<mfem::FunctionCoefficient>(
      name, [&val](const mfem::Vector &) -> mfem::real_t { return val; });
}

void
MFEMProblem::addVectorPostprocessor(const std::string & type,
                                    const std::string & name,
                                    InputParameters & parameters)
{
  if (parameters.getSystemAttributeName() == "MFEMExecutedObject")
  {
    checkUserObjectNameCollision(name, "VectorPostprocessor");
    addObject<MFEMExecutedObject>(type, name, parameters);
  }
  else
    ExternalProblem::addVectorPostprocessor(type, name, parameters);
}

InputParameters
MFEMProblem::addMFEMFESpaceFromMOOSEVariable(InputParameters & parameters)
{

  InputParameters fespace_params = _factory.getValidParams("MFEMGenericFESpace");
  InputParameters variable_params = _factory.getValidParams("MFEMVariable");

  const auto family = Utility::string_to_enum<FEFamily>(parameters.get<MooseEnum>("family"));
  auto order = static_cast<int>(parameters.get<MooseEnum>("order"));
  const auto dim = mesh().dimension();

  std::string space;
  int vdim = 1;

  switch (family)
  {
    case FEFamily::LAGRANGE:
      space = "H1";
      break;
    case FEFamily::NEDELEC_ONE:
      space = "ND";
      break;
    case FEFamily::RAVIART_THOMAS:
      space = "RT";
      --order;
      break;
    case FEFamily::MONOMIAL:
    case FEFamily::L2_LAGRANGE:
      space = "L2";
      break;
    case FEFamily::LAGRANGE_VEC:
      space = "H1";
      vdim = dim;
      break;
    case FEFamily::MONOMIAL_VEC:
    case FEFamily::L2_LAGRANGE_VEC:
      space = "L2";
      vdim = dim;
      break;
    default:
      mooseError("Unable to set MFEM FESpace for MOOSE variable");
      break;
  }

  // Create fespace name. If this already exists, we will reuse this for
  // the mfem variable ("gridfunction"). If using AMR, this implies all
  // variables sharing the fespace are affected.
  const auto fec_name = space + "_" + std::to_string(dim) + "D_P" + std::to_string(order);
  const auto fes_name = fec_name + "_X" + std::to_string(vdim);

  // Set all fespace parameters.
  fespace_params.set<std::string>("fec_name") = fec_name;
  fespace_params.set<int>("vdim") = vdim;

  if (!hasMFEMObject("MFEMFESpace", fes_name))
    addFESpace("MFEMGenericFESpace", fes_name, fespace_params);

  variable_params.set<MFEMFESpaceName>("fespace") = fes_name;

  return variable_params;
}

void
MFEMProblem::displaceMesh()
{
  // Displace mesh
  if (mesh().shouldDisplace())
  {
    mesh().displace(cast_ref<mfem::GridFunction const &>(getMeshDisplacementGridFunction()));
    // TODO: update FESpaces GridFunctions etc for transient solves
  }
}

const mfem::ParGridFunction &
MFEMProblem::getMeshDisplacementGridFunction()
{
  return *getGridFunction(mesh().getMeshDisplacementVariable());
}

void
MFEMProblem::rebalanceMesh(mfem::ParMesh & pmesh)
{
  if (pmesh.Nonconforming())
  {
    pmesh.Rebalance();
    updateFESpaces();
    updateGridFunctions();
  }
}

void
MFEMProblem::updateFESpaces()
{
  for (const auto & fe_space_pair : _problem_data.fespaces)
    fe_space_pair.second->Update();
}

void
MFEMProblem::updateGridFunctions()
{
  for (const auto & gridfunction_pair : _problem_data.gridfunctions)
    gridfunction_pair.second->Update();
}

std::vector<VariableName>
MFEMProblem::getAuxVariableNames()
{
  return systemBaseAuxiliary().getVariableNames();
}

MFEMMesh &
MFEMProblem::mesh()
{
  auto * mfem_mesh = dynamic_cast<MFEMMesh *>(&_mesh);
  mooseAssert(mfem_mesh,
              "The mesh for an MFEMProblem must be MFEMFileMesh or MFEMMeshGeneratorMesh.");
  return *mfem_mesh;
}

const MFEMMesh &
MFEMProblem::mesh() const
{
  return const_cast<MFEMProblem *>(this)->mesh();
}

void
MFEMProblem::addSubMesh(const std::string & var_type,
                        const std::string & var_name,
                        InputParameters & parameters)
{
  auto & mfem_submesh = *addObject<MFEMSubMesh>(var_type, var_name, parameters).front();
  // Register submesh.
  getProblemData().submeshes.Register(var_name, mfem_submesh.getSubMesh());
}

void
MFEMProblem::addTransfer(const std::string & transfer_name,
                         const std::string & name,
                         InputParameters & parameters)
{
  if (parameters.getBase() == "MFEMSubMeshTransfer")
    addObject<MFEMExecutedObject>(transfer_name, name, parameters);
  else
    ExternalProblem::addTransfer(transfer_name, name, parameters);
}

void
MFEMProblem::addInitialCondition(const std::string & ic_name,
                                 const std::string & name,
                                 InputParameters & parameters)
{
  // Constant initial conditions of global scalar variables, such as those created from their
  // 'initial_condition' parameter, set the replicated value directly
  if (parameters.have_parameter<VariableName>("variable") &&
      _problem_data.global_scalar_variables.Has(parameters.get<VariableName>("variable")))
  {
    const auto & var_name = parameters.get<VariableName>("variable");
    if (ic_name != "ScalarConstantIC" && ic_name != "ConstantIC")
      parameters.paramError(
          "variable",
          "Initial conditions of type '",
          ic_name,
          "' cannot be applied to MFEM global scalar variable '",
          var_name,
          "'. Use its 'initial_condition' parameter, or a ConstantIC or ScalarConstantIC, "
          "instead.");
    getGlobalScalarVariableValue(var_name) = parameters.get<Real>("value");
    return;
  }
  addObject<MFEMExecutedObject>(ic_name, name, parameters);
}

void
MFEMProblem::executeMFEMObjects(const ExecFlagType & exec_type)
{
  std::vector<MFEMExecutedObject *> objects;
  theWarehouse()
      .query()
      .condition<AttribSystem>("MFEMExecutedObject")
      .condition<AttribExecOns>(exec_type)
      .condition<AttribThread>(0)
      .queryInto(objects);

  std::map<std::string, const MFEMExecutedObject *> suppliers;
  for (auto * const object : objects)
    for (const auto & item : object->getSuppliedItems())
    {
      const auto [it, inserted] = suppliers.emplace(item, object);
      if (!inserted && it->second != object)
        mooseError("MFEM executed-object dependency ambiguity on ",
                   exec_type,
                   ": both '",
                   it->second->name(),
                   "' and '",
                   object->name(),
                   "' supply '",
                   item,
                   "'.");
    }

  for (auto * const object : objects)
  {
    object->initialize();
    object->execute();
    object->finalize();

    if (auto * const pp = dynamic_cast<const Postprocessor *>(object))
    {
      _reporter_data.finalize(pp->PPName());
      setPostprocessorValueByName(pp->PPName(), pp->getValue());
    }

    if (auto * const vpp = dynamic_cast<VectorPostprocessor *>(object))
      _reporter_data.finalize(vpp->PPName());
  }
}

std::string
MFEMProblem::solverTypeString(const unsigned int libmesh_dbg_var(solver_sys_num))
{
  mooseAssert(solver_sys_num == 0, "All mfem systems must use the same solver right now.");

  std::vector<std::string> solvers;

  if (const auto * ns = getProblemData().nonlinear_solver.get())
    solvers.push_back(MooseUtils::prettyCppType(ns));

  if (const auto * js = getProblemData().jacobian_solver.get())
  {
    solvers.push_back(MooseUtils::prettyCppType(js));
    if (const std::string * pc = js->queryParam<MFEMSolverName>("preconditioner"))
      solvers.push_back(MooseUtils::prettyCppType(
          &getMFEMObject<Moose::MFEM::LinearSolverBase>("Moose::MFEM::SolverBase", *pc)));
  }

  return solvers.empty() ? "None" : MooseUtils::stringJoin(solvers);
}

bool
MFEMProblem::hasMFEMObject(const std::string & system, const std::string & name) const
{
  std::vector<MooseObject *> objs;
  theWarehouse()
      .query()
      .condition<AttribSystem>(system)
      .condition<AttribThread>(0)
      .condition<AttribName>(name)
      .queryInto(objs);
  return !objs.empty();
}

#endif
