//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SubChannelDelta.h"
#include "SolutionHandle.h"
#include "FEProblemBase.h"
#include "Function.h"
#include "MooseMesh.h"
#include "MooseVariable.h"
#include "SubProblem.h"
#include "libmesh/system.h"
#include "SCM.h"

registerMooseObject("SubChannelApp", SubChannelDelta);

InputParameters
SubChannelDelta::validParams()
{
  InputParameters params = GeneralPostprocessor::validParams();
  params += SCMAssemblyInterface::validParams();
  params.addClassDescription(
      "Calculates an absolute overall inlet-mass-flow-rate weighted difference, of a chosen "
      "variable, for the whole subchannel assembly, from inlet to outlet");
  params.addRequiredParam<AuxVariableName>("variable", "Variable you want the delta of");
  return params;
}

SubChannelDelta::SubChannelDelta(const InputParameters & parameters)
  : GeneralPostprocessor(parameters),
    SCMAssemblyInterface(this),
    _mesh(SCM::getConstMesh<SubChannelMesh>(_fe_problem.mesh())),
    _variable(getParam<AuxVariableName>("variable")),
    _value(0)
{
}

void
SubChannelDelta::execute()
{
  auto nz = _mesh.getNumOfAxialCells(_scm_assembly);
  auto n_channels = _mesh.getNumOfChannels(_scm_assembly);
  // Creating a solution handle is collective, so it must happen on every processor
  auto Soln = SolutionHandle(_fe_problem.getVariable(/*tid*/ 0, _variable));
  auto mdot_soln = SolutionHandle(_fe_problem.getVariable(/*tid*/ 0, "mdot"));
  // Only the rank that owns the assembly holds its solution
  if (!ownsSCMAssembly())
    return;

  auto mass_flow_in = 0.0;
  auto sum_Delta_mass_flow_in = 0.0;
  for (const auto i_ch : make_range(n_channels))
  {
    auto * node_in = _mesh.getChannelNode(i_ch, 0, _scm_assembly);
    auto * node_out = _mesh.getChannelNode(i_ch, nz, _scm_assembly);
    mass_flow_in += mdot_soln(node_in);
    auto Delta = std::abs(Soln(node_in) - Soln(node_out));
    sum_Delta_mass_flow_in += Delta * mdot_soln(node_in);
  }

  _value = sum_Delta_mass_flow_in / mass_flow_in;
}

void
SubChannelDelta::finalize()
{
  // The solution of the assembly is only available on the rank that owns it
  _communicator.broadcast(_value, scmAssemblyProcessorId());
}

Real
SubChannelDelta::getValue() const
{
  return _value;
}
