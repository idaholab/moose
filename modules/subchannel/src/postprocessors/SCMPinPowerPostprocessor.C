//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SCMPinPowerPostprocessor.h"
#include "FEProblemBase.h"
#include "MooseMesh.h"
#include "SCM.h"
#include "SubChannel1PhaseProblem.h"

registerMooseObject("SubChannelApp", SCMPinPowerPostprocessor);

InputParameters
SCMPinPowerPostprocessor::validParams()
{
  InputParameters params = GeneralPostprocessor::validParams();
  params += SCMAssemblyInterface::validParams();
  params.addClassDescription(
      "Calculates the total heat rate that goes into the coolant from all the heated fuel-pins "
      "based on aux variable q_prime");
  return params;
}

SCMPinPowerPostprocessor::SCMPinPowerPostprocessor(const InputParameters & parameters)
  : GeneralPostprocessor(parameters),
    SCMAssemblyInterface(this),
    _mesh(SCM::getConstMesh<SubChannelMesh>(_fe_problem.mesh())),
    _scm_problem(SCM::getConstProblem<SubChannel1PhaseProblem>(_fe_problem)),
    _value(0)
{
}

void
SCMPinPowerPostprocessor::execute()
{
  // Only the rank that owns the assembly holds its solution
  if (!ownsSCMAssembly())
    return;
  const auto nz = _mesh.getNumOfAxialCells(_scm_assembly);
  const auto n_channels = _mesh.getNumOfChannels(_scm_assembly);
  auto power = 0.0;
  for (const auto iz : make_range(1u, nz + 1))
    for (const auto i_ch : make_range(n_channels))
      power += _scm_problem.getAddedHeatPin(i_ch, iz, _scm_assembly);
  _value = power;
}

void
SCMPinPowerPostprocessor::finalize()
{
  // The solution of the assembly is only available on the rank that owns it
  _communicator.broadcast(_value, scmAssemblyProcessorId());
}

Real
SCMPinPowerPostprocessor::getValue() const
{
  return _value;
}
