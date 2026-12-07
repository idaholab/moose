//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "NullSpace.h"
#include "FEProblemBase.h"
#include "NonlinearSystem.h"
#include "ParallelUniqueId.h"

#include "libmesh/function_base.h"
#include "libmesh/fe_interface.h"

namespace
{
/**
 * Adapts one mode of a NullSpace to the libMesh function interface that System::project_vector
 * takes. libMesh passes the first scalar number of a variable as the component index.
 */
class NullSpaceModeFunction : public libMesh::FunctionBase<Number>
{
public:
  NullSpaceModeFunction(const NullSpace & null_space,
                        const unsigned int mode,
                        const std::unordered_map<unsigned int, unsigned int> & component_to_index)
    : _null_space(null_space), _mode(mode), _component_to_index(component_to_index)
  {
  }

  std::unique_ptr<libMesh::FunctionBase<Number>> clone() const override
  {
    return std::make_unique<NullSpaceModeFunction>(*this);
  }

  Number operator()(const Point &, const Real) override
  {
    mooseError("NullSpaceModeFunction is evaluated by component only");
  }

  void operator()(const Point &, const Real, DenseVector<Number> &) override
  {
    mooseError("NullSpaceModeFunction is evaluated by component only");
  }

  Number component(const unsigned int i, const Point & p, const Real) override
  {
    ParallelUniqueId puid;
    return _null_space.value(_mode, libmesh_map_find(_component_to_index, i), p, puid.id);
  }

private:
  const NullSpace & _null_space;
  const unsigned int _mode;
  const std::unordered_map<unsigned int, unsigned int> & _component_to_index;
};
}

InputParameters
NullSpace::validParams()
{
  InputParameters params = MooseObject::validParams();
  params += MeshChangedInterface::validParams();
  params.addRequiredParam<std::vector<VariableName>>(
      "variables", "The variables of one nonlinear system that the modes are defined on");
  params.addRequiredParam<MultiMooseEnum>(
      "spaces",
      MultiMooseEnum("nullspace transpose_nullspace near_nullspace"),
      "The spaces of the Jacobian that the modes belong to. The nullspace holds the solution "
      "components that the Jacobian maps to zero. The transpose nullspace holds the residual "
      "components that no solution can produce, which the linear solver removes from the right "
      "hand side. The near nullspace guides the coarse spaces of algebraic multigrid.");
  params.registerBase("NullSpace");
  params.registerSystemAttributeName("NullSpace");
  return params;
}

NullSpace::NullSpace(const InputParameters & parameters)
  : MooseObject(parameters),
    MeshChangedInterface(parameters),
    _variables(getParam<std::vector<VariableName>>("variables")),
    _nl(checkedSystem()),
    _spaces(getParam<MultiMooseEnum>("spaces")),
    _modes_current(false)
{
}

NonlinearSystemBase &
NullSpace::checkedSystem()
{
  auto & problem = *getCheckedPointerParam<FEProblemBase *>("_fe_problem_base");
  const auto & first = _variables.front();
  NonlinearSystemBase * nl_ptr = nullptr;
  for (const auto sys_num : make_range(problem.numNonlinearSystems()))
    if (problem.getNonlinearSystemBase(sys_num).hasVariable(first))
      nl_ptr = &problem.getNonlinearSystemBase(sys_num);
  if (!nl_ptr)
    paramError(
        "variables", "Variable '", first, "' is not a field variable of a nonlinear system.");
  auto & nl = *nl_ptr;
  if (!dynamic_cast<NonlinearSystem *>(&nl))
    paramError("variables",
               "Nonlinear system '",
               nl.name(),
               "' does not support nullspaces because it is not a NonlinearSystem.");

  if (std::set<VariableName>(_variables.begin(), _variables.end()).size() != _variables.size())
    paramError("variables", "A variable is listed more than once.");
  for (const auto & var : _variables)
  {
    if (!nl.hasVariable(var))
      paramError("variables",
                 "Variable '",
                 var,
                 "' is not a field variable of nonlinear system '",
                 nl.name(),
                 "', which holds variable '",
                 first,
                 "'.");
    const auto & moose_var = nl.getVariable(0, var);
    if (moose_var.isVector() || moose_var.isArray())
      paramError("variables", "Variable '", var, "' is not a standard field variable.");
    // A projection onto a C1 space needs the gradient of each mode
    if (libMesh::FEInterface::get_continuity(moose_var.feType()) == libMesh::C_ONE)
      paramError("variables", "Variable '", var, "' has a C1 family, which is not supported.");
  }
  return nl;
}

const std::vector<libMesh::NumericVector<libMesh::Number> *> &
NullSpace::modes()
{
  if (_modes_current)
    return _modes;

  auto & sys = _nl.system();
  std::unordered_map<unsigned int, unsigned int> component_to_index;
  std::vector<unsigned int> var_nums;
  for (const auto i : index_range(_variables))
  {
    var_nums.push_back(sys.variable_number(_variables[i]));
    component_to_index[sys.variable_scalar_number(var_nums.back(), 0)] = i;
  }

  setupModes();

  _mode_vectors.resize(numModes());
  _modes.clear();
  for (const auto mode : make_range(numModes()))
  {
    auto & vec = _mode_vectors[mode];
    if (!vec)
      vec = libMesh::NumericVector<Number>::build(_communicator);
    vec->init(sys.n_dofs(), sys.n_local_dofs(), false, libMesh::PARALLEL);
    NullSpaceModeFunction f(*this, mode, component_to_index);
    sys.project_vector(*vec, &f, nullptr, -1, std::nullopt, var_nums);
    _modes.push_back(vec.get());
  }

  _modes_current = true;
  return _modes;
}
