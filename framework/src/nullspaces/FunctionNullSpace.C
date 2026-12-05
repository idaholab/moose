//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "FunctionNullSpace.h"
#include "FEProblemBase.h"
#include "Function.h"

registerMooseObject("MooseApp", FunctionNullSpace);

InputParameters
FunctionNullSpace::validParams()
{
  InputParameters params = NullSpace::validParams();
  params.addClassDescription(
      "One mode whose value on each variable is a function of position, such as the constant "
      "field of a pure Neumann diffusion problem.");
  params.addRequiredParam<std::vector<FunctionName>>(
      "functions",
      "The value of the mode on each variable, one function per variable. A number gives a "
      "constant function.");
  return params;
}

FunctionNullSpace::FunctionNullSpace(const InputParameters & parameters) : NullSpace(parameters)
{
  const auto & names = getParam<std::vector<FunctionName>>("functions");
  if (names.size() != _variables.size())
    paramError("functions", "The number of functions must equal the number of variables.");

  auto & problem = *getCheckedPointerParam<FEProblemBase *>("_fe_problem_base");
  _functions.resize(problem.numThreads());
  for (const auto tid : index_range(_functions))
    for (const auto & name : names)
      _functions[tid].push_back(&problem.getFunction(name, tid));
}

Real
FunctionNullSpace::value(const unsigned int libmesh_dbg_var(mode),
                         const unsigned int i,
                         const Point & p,
                         const THREAD_ID tid) const
{
  mooseAssert(mode == 0, "FunctionNullSpace has one mode");
  return _functions[tid][i]->value(0, p);
}
