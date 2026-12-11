//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#pragma once

#include "Attributes.h"
#include "ExternalProblem.h"
#include "MFEMProblemData.h"
#include "MFEMWeakFormBase.h"
#include "MFEMMesh.h"
#include "MFEMRefinementMarker.h"
#include "MFEMComplexVariable.h"
#include "MFEMProblemComposer.h"
#include "ProblemOperatorBase.h"

#include <map>

namespace Moose::MFEM
{
struct SolutionState;
}

class MFEMProblem : public ExternalProblem
{
public:
  /**
   * Return the input parameters used to construct an MFEM problem.
   */
  static InputParameters validParams();

  /**
   * Construct an MFEM problem from the supplied parameters.
   */
  MFEMProblem(const InputParameters & params);

  /**
   * Destroy the MFEM problem.
   */
  virtual ~MFEMProblem() {}

  virtual void initialSetup() override;
  virtual void execute(const ExecFlagType & exec_type) override;
  virtual void externalSolve() override {}
  virtual void syncSolutions(Direction) override {}

  /**
   * Overwritten mesh() method from base MooseMesh to retrieve the correct mesh type, in this case
   * MFEMMesh.
   */
  virtual MFEMMesh & mesh() override;
  virtual const MFEMMesh & mesh() const override;
  using ExternalProblem::mesh;

  /**
   * Returns all the variable names from the auxiliary system base. This is helpful in the
   * syncSolutions() method when transferring variable data.
   */
  virtual std::vector<VariableName> getAuxVariableNames();

  template <typename T>
  std::vector<std::shared_ptr<T>>
  addObject(const std::string & type, const std::string & name, InputParameters & parameters)
  {
    return ExternalProblem::addObject<T>(type, name, parameters, /*threaded=*/false);
  }

  void addBoundaryCondition(const std::string & bc_name,
                            const std::string & name,
                            InputParameters & parameters) override;

  void addMaterial(const std::string & material_name,
                   const std::string & name,
                   InputParameters & parameters) override;

  void addFunctorMaterial(const std::string & material_name,
                          const std::string & name,
                          InputParameters & parameters) override;

  /**
   * Add an MFEM FESpace to the problem.
   */
  void addFESpace(const std::string & type, const std::string & name, InputParameters & parameters);

  /**
   * Add an MFEMFESpaceHierarchy to the problem.
   */
  void addFESpaceHierarchy(const std::string & type,
                           const std::string & name,
                           InputParameters & parameters);

  /**
   * Set the mesh used by MFEM.
   */
  void setMesh();

  /**
   * Add an MFEM SubMesh to the problem.
   */
  void addSubMesh(const std::string & type, const std::string & name, InputParameters & parameters);

  /**
   * Add transfers between MultiApps and/or MFEM SubMeshes.
   */
  void addTransfer(const std::string & transfer_name,
                   const std::string & name,
                   InputParameters & parameters) override;
  /**
   * Override of ExternalProblem::addVariable. Sets an MFEM grid function or global scalar
   * variable (and time derivative, for transient problems) to be used in the MFEM solve.
   */
  virtual void addVariable(const std::string & var_type,
                           const std::string & var_name,
                           InputParameters & parameters) override;

  /**
   * Adds one MFEM GridFunction to be used in the MFEM solve.
   */
  void addGridFunction(const std::string & var_type,
                       const std::string & var_name,
                       InputParameters & parameters);

  /**
   * Adds one MFEM global scalar variable to be used in the MFEM solve, either directly or from a
   * MOOSE variable of the SCALAR family.
   */
  void addGlobalScalarVariable(const std::string & var_type,
                               const std::string & var_name,
                               InputParameters & parameters);

  using ExternalProblem::addAuxVariable;
  /**
   * Override of ExternalProblem::addAuxVariable. Sets a
   * MFEM grid function to be used in the MFEM solve.
   */
  void addAuxVariable(const std::string & var_type,
                      const std::string & var_name,
                      InputParameters & parameters) override;

  /**
   * Override of FEProblemBase::addElementalFieldVariable to be a no-op because we do not use the
   * Marker/Indicator objects designed to work with libMesh infrastructure
   */
  void
  addElementalFieldVariable(const std::string &, const std::string &, InputParameters &) override
  {
  }

  /**
   * Override of ExternalProblem::addKernel. Creates the MOOSE-side MFEM kernel wrapper and the
   * corresponding MFEM kernel to be used in the MFEM solve.
   */
  void addKernel(const std::string & kernel_name,
                 const std::string & name,
                 InputParameters & parameters) override;

  /**
   * Override of FEProblemBase::addScalarKernel. Creates an MFEM global scalar kernel contributing
   * to the equation of an MFEM global scalar variable.
   */
  void addScalarKernel(const std::string & kernel_name,
                       const std::string & name,
                       InputParameters & parameters) override;

  /**
   * Adds a real component kernel to the parent MFEMComplexKernel.
   */
  void addRealComponentToKernel(const std::string & kernel_name,
                                const std::string & name,
                                InputParameters & parameters);

  /**
   * Adds an imaginary component kernel to the parent MFEMComplexKernel.
   */
  void addImagComponentToKernel(const std::string & kernel_name,
                                const std::string & name,
                                InputParameters & parameters);

  /**
   * Adds a real component BC to the parent MFEMComplexIntegratedBC.
   */
  void addRealComponentToBC(const std::string & kernel_name,
                            const std::string & name,
                            InputParameters & parameters);

  /**
   * Adds an imaginary component BC to the parent MFEMComplexIntegratedBC.
   */
  void addImagComponentToBC(const std::string & kernel_name,
                            const std::string & name,
                            InputParameters & parameters);

  /**
   * Adds the kernel whose linear form couples the variables of the MFEMGlobalScalarCouplingKernel
   * named @p coupling_name.
   */
  void addLinearFormToGlobalScalarCouplingKernel(const std::string & kernel_name,
                                                 const std::string & coupling_name,
                                                 InputParameters & parameters);

  /**
   * Adds the integrated BC whose linear form couples the variables of the
   * MFEMGlobalScalarCouplingBC named @p coupling_name.
   */
  void addLinearFormToGlobalScalarCouplingBC(const std::string & bc_name,
                                             const std::string & coupling_name,
                                             InputParameters & parameters);

  /**
   * Add an MFEM WeakForm to the problem.
   */
  void addWeakForm(const std::string & weak_form_name,
                   const std::string & name,
                   InputParameters & parameters);

  /**
   * Add default weak form if none has been added by the user
   */
  virtual std::shared_ptr<MFEMWeakFormBase> addDefaultWeakForm();

  /**
   * Set all MFEM EquationSystems for this problem
   */
  void setEquationSystems();

  /**
   * Return the EquationSystem built by the weak form named @p weak_form_name. If the name is
   * empty, return the problem's sole EquationSystem; it is an error to omit the name when more
   * than one weak form has been added, since the choice would otherwise be silently arbitrary.
   */
  std::shared_ptr<Moose::MFEM::EquationSystem>
  getEquationSystem(const std::string & weak_form_name = "") const;

  /**
   * Method called in AddMFEMProblemComposerAction which will create the problem composer.
   */
  void addProblemComposer(const std::string & composer_type,
                          const std::string & name,
                          InputParameters & parameters);

  /**
   * Add default problem composer if none has been added by the user
   */
  virtual std::shared_ptr<MFEMProblemComposer> addDefaultProblemComposer();

  /**
   * Set all MFEM ProblemOperators to solve in this problem
   */
  void setProblemOperators();

  /**
   * Get vector of all ProblemOperators added to this problem.
   */
  std::vector<std::shared_ptr<Moose::MFEM::ProblemOperatorBase>> & getProblemOperators();

  /**
   * Override of ExternalProblem::addAuxKernel. Creates the MOOSE-side MFEM auxkernel wrapper.
   */
  void addAuxKernel(const std::string & kernel_name,
                    const std::string & name,
                    InputParameters & parameters) override;

  /**
   * Override of ExternalProblem::addFunction. Creates a corresponding MFEM Coefficient or
   * VectorCoefficient object for the added MOOSE function.
   */
  void addFunction(const std::string & type,
                   const std::string & name,
                   InputParameters & parameters) override;
  /**
   * Override of FEProblemBase::addConstraint. Creates the MOOSE-side MFEM constraint.
   */
  void addConstraint(const std::string & constraint_name,
                     const std::string & name,
                     InputParameters & parameters) override;

  /**
   * Add an MFEM initial condition to the problem.
   */
  void addInitialCondition(const std::string & ic_name,
                           const std::string & name,
                           InputParameters & parameters) override;

  /**
   * Override of ExternalProblem::addPostprocessor. In addition to
   * creating the postprocessor object, it will create a coefficient
   * that will hold its value.
   */
  void addPostprocessor(const std::string & type,
                        const std::string & name,
                        InputParameters & parameters) override;

  /**
   * Add a vector postprocessor and register its vectors with the MFEM execution system.
   */
  void addVectorPostprocessor(const std::string & type,
                              const std::string & name,
                              InputParameters & parameters) override;

  /**
   * Override of FEProblemBase::addIndicator. Creates the MFEMIndicator used when setting up
   * adaptive mesh refinement later.
   */
  void addIndicator(const std::string & type,
                    const std::string & name,
                    InputParameters & parameters) override;

  /**
   * Override of FEProblemBase::addMarker. Creates the MFEMRefinementMarker used for adaptive mesh
   * refinement.
   */
  void addMarker(const std::string & type,
                 const std::string & name,
                 InputParameters & parameters) override;

  /**
   * Method called in AddMFEMSolverAction which records a solver for later dependency-ordered
   * construction.
   */
  virtual void addMFEMSolver(const std::string & user_object_name,
                             const std::string & name,
                             InputParameters & parameters);

  /**
   * Construct recorded MFEM solvers in dependency order and select the problem driver solver(s).
   */
  virtual void resolveMFEMSolvers();

  /**
   * Execute MFEM executed objects scheduled on the supplied execute flag.
   */
  void executeMFEMObjects(const ExecFlagType & exec_type);

  /**
   * Method used to get an mfem FEC depending on the variable family specified in the input file.
   * This method is used in addAuxVariable to help create the MFEM grid function that corresponds to
   * a given MOOSE aux-variable.
   */
  InputParameters addMFEMFESpaceFromMOOSEVariable(InputParameters & moosevar_params);

  /**
   * Method to get the PropertyManager object for storing material
   * properties and converting them to MFEM coefficients. This is used
   * by Material and Kernel classes (among others).
   */
  Moose::MFEM::CoefficientManager & getCoefficients() { return _problem_data.coefficients; }

  /**
   * Method to get the current MFEMProblemData object storing the
   * current data specifying the FE problem.
   */
  MFEMProblemData & getProblemData() { return _problem_data; }

  /**
   * Return the current MFEM problem data in a const context.
   */
  const MFEMProblemData & getProblemData() const { return _problem_data; }

  /**
   * Return the MPI communicator associated with this FE problem's mesh.
   */
  MPI_Comm getComm() { return getProblemData().comm; }

  /**
   * Return the ParMesh associated with a particular variable.
   */
  const mfem::ParMesh & getMFEMVariableMesh(std::string var_name)
  {
    if (_problem_data.gridfunctions.Has(var_name))
      return *_problem_data.gridfunctions.Get(var_name)->ParFESpace()->GetParMesh();
    else if (_problem_data.cmplx_gridfunctions.Has(var_name))
      return *_problem_data.cmplx_gridfunctions.Get(var_name)->ParFESpace()->GetParMesh();
    else
      mooseError("Variable " + var_name +
                 " not found in MFEMProblem real or complex gridfunctions.");
  }

  /**
   * Displace the mesh, if mesh displacement is enabled.
   */
  void displaceMesh();

  /**
   * Rebalance the (necessarily nonconforming) mesh.
   */
  void rebalanceMesh(mfem::ParMesh & pmesh);

  /**
   * Returns reference to the displacement GridFunction to apply to nodes.
   */
  const mfem::ParGridFunction & getMeshDisplacementGridFunction();

  Moose::FEBackend feBackend() const override { return Moose::FEBackend::MFEM; }

  std::string solverTypeString(unsigned int solver_sys_num) override;

  /**
   * Calls Update() on all FE spaces
   */
  void updateFESpaces();

  /**
   * Calls Update() on all gridfunctions
   */
  void updateGridFunctions();

  /**
   * If AMR is enabled, request (and perform if needed) h-refinement
   */
  bool hRefine() { return _problem_data.refiner && _problem_data.refiner->hRefine(); }

  /**
   * If AMR is enabled, request (and perform if needed) p-refinement
   */
  bool pRefine() { return _problem_data.refiner && _problem_data.refiner->pRefine(); }

  /**
   * @returns a shared pointer to an MFEM parallel grid function
   */
  std::shared_ptr<mfem::ParGridFunction> getGridFunction(const std::string & name)
  {
    return _problem_data.gridfunctions.GetShared(name);
  }

  /**
   * @returns a shared pointer to an MFEM parallel complex grid function
   */
  std::shared_ptr<mfem::ParComplexGridFunction> getComplexGridFunction(const std::string & name)
  {
    return _problem_data.cmplx_gridfunctions.GetShared(name);
  }

  /**
   * @returns a reference to the replicated value of an MFEM global scalar variable
   */
  mfem::Vector & getGlobalScalarVariableValue(const std::string & name);

  /**
   * Enumerates the supported numeric representations for MFEM variables and operators.
   */
  enum class NumericType
  {
    REAL,
    COMPLEX
  };

  /**
   * Retrieve the numeric type of the problem.
   */
  NumericType getNumericType() const { return _num_type; }

  /**
   * Retrieve an MFEM object from the warehouse by system and name.
   */
  template <typename T>
  T & getMFEMObject(const std::string & system,
                    const std::string & name,
                    const THREAD_ID tid = 0) const;

  /**
   * Determine whether an MFEM object with the supplied system and name exists.
   */
  bool hasMFEMObject(const std::string & system, const std::string & name) const;

  /**
   * Return the default assembly level to use for EquationSystem assembly.
   */
  mfem::AssemblyLevel assemblyLevel() const { return _assembly_level; }

  /**
   * Set the default assembly level to use for EquationSystem assembly. Called by the MFEM
   * executioners, which own the user-facing assembly_level parameter, during their construction;
   * weak forms read it back when building their EquationSystems in setEquationSystems().
   */
  void setAssemblyLevel(mfem::AssemblyLevel assembly_level) { _assembly_level = assembly_level; }

protected:
  /**
   * Verify that a primary variable's numeric type matches the problem's equation system.
   */
  void validateVariableNumericType(const std::string & var_type,
                                   const std::string & var_name) const;

  /**
   * Whether the variable with parameters @p parameters is a global scalar variable, which MFEM and
   * MOOSE variable types alike declare through the SCALAR family.
   */
  static bool isGlobalScalarVariable(const InputParameters & parameters);

  /**
   * Adds the object, of base type T and registered type @p type, whose linear form couples the
   * variables of @p parent. Errors unless @p parent is an MFEMGlobalScalarCoupling.
   */
  template <typename T, typename Parent>
  void addLinearFormToGlobalScalarCoupling(const std::string & type,
                                           Parent & parent,
                                           InputParameters & parameters);

  struct MFEMSolverDefinition
  {
    std::string type;
    InputParameters * parameters;
    bool referenced = false;
  };

  /**
   * Aggregated MFEM-side state for meshes, spaces, variables, coefficients, and solvers.
   */
  MFEMProblemData _problem_data;

  /**
   * The numeric representation currently active for this problem.
   */
  NumericType _num_type;

  /**
   * Solver definitions recorded by AddMFEMSolverAction before the dependency resolver constructs
   * them. Each key is the user-provided solver object name, which corresponds to a child block
   * name under [Solvers]. Solver parameters of type MFEMSolverName refer to these same keys when
   * declaring dependencies between solver objects.
   */
  std::map<std::string, MFEMSolverDefinition> _mfem_solver_definitions;

  /// Restartable MFEM solution state associated with this problem.
  Moose::MFEM::SolutionState & _solution_state_data;

  /**
   * The problem operator builders for this mfem problem.
   */
  std::shared_ptr<MFEMProblemComposer> _problem_composer;
  /**
   * Vector of MFEM problem operators executed in this problem.
   */
  std::vector<std::shared_ptr<Moose::MFEM::ProblemOperatorBase>> _problem_operators;

  /**
   * Default assembly level to use for EquationSystem assembly. Defaults to the same level as the
   * assembly_level parameter shared by the MFEM executioners, so that the value is well-defined
   * even if no MFEM executioner is in use.
   */
  mfem::AssemblyLevel _assembly_level{mfem::AssemblyLevel::LEGACY};
};

template <typename T>
T &
MFEMProblem::getMFEMObject(const std::string & system,
                           const std::string & name,
                           const THREAD_ID tid) const
{
  std::vector<T *> objs;
  theWarehouse()
      .query()
      .condition<AttribSystem>(system)
      .condition<AttribThread>(tid)
      .condition<AttribName>(name)
      .queryInto(objs);
  if (objs.empty())
    mooseError("Unable to find MFEM object with system '" + system + "' and name '" + name + "'");
  mooseAssert(objs.size() == 1, "Shouldn't find more than one object with given system and name");
  return *(objs[0]);
}

#endif
