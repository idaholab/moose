//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SCMTHPowerPostprocessor.h"
#include "FEProblemBase.h"
#include "SolutionHandle.h"
#include "MooseMesh.h"
#include "SCM.h"
#include "SubChannel1PhaseProblem.h"

registerMooseObject("SubChannelApp", SCMTHPowerPostprocessor);

InputParameters
SCMTHPowerPostprocessor::validParams()
{
  InputParameters params = GeneralPostprocessor::validParams();
  params += SCMAssemblyInterface::validParams();
  params.addClassDescription(
      "Calculates the total power of the subchannel assembly $[W]$ via the "
      "thermal-hydraulic enthalpy flow rate balance between inlet and outlet.");
  return params;
}

SCMTHPowerPostprocessor::SCMTHPowerPostprocessor(const InputParameters & parameters)
  : GeneralPostprocessor(parameters),
    SCMAssemblyInterface(this),
    _mesh(SCM::getConstMesh<SubChannelMesh>(_fe_problem.mesh())),
    _value(0)
{
  SCM::getConstProblem<SubChannel1PhaseProblem>(_fe_problem);
}

void
SCMTHPowerPostprocessor::execute()
{
  const auto n_channels = _mesh.getNumOfChannels(_scm_assembly);
  auto n_cells = _mesh.getNumOfAxialCells(_scm_assembly);
  auto mdot_soln = SolutionHandle(_fe_problem.getVariable(0, "mdot"));
  auto h_soln = SolutionHandle(_fe_problem.getVariable(0, "h"));
  // Creating a solution handle is collective, so it must happen on every processor
  // Only the rank that owns the assembly holds its solution
  if (!ownsSCMAssembly())
    return;

  Real power_in = 0.0;
  Real power_out = 0.0;

  for (const auto i_ch : make_range(n_channels))
  {
    auto * node_in = _mesh.getChannelNode(i_ch, 0, _scm_assembly);
    auto * node_out = _mesh.getChannelNode(i_ch, n_cells, _scm_assembly);

    const Real mdot_in = mdot_soln(node_in);
    const Real h_in = h_soln(node_in);
    const Real mdot_out = mdot_soln(node_out);
    const Real h_out = h_soln(node_out);

    power_in += mdot_in * h_in;
    power_out += mdot_out * h_out;
  }

  _value = power_out - power_in;
}

void
SCMTHPowerPostprocessor::finalize()
{
  // The solution of the assembly is only available on the rank that owns it
  _communicator.broadcast(_value, scmAssemblyProcessorId());
}

Real
SCMTHPowerPostprocessor::getValue() const
{
  return _value;
}
