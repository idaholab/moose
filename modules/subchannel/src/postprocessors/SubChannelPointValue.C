//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SubChannelPointValue.h"
#include "SolutionHandle.h"
#include "FEProblemBase.h"
#include "Function.h"
#include "MooseMesh.h"
#include "MooseVariable.h"
#include "SubProblem.h"
#include "SCM.h"

registerMooseObject("SubChannelApp", SubChannelPointValue);

InputParameters
SubChannelPointValue::validParams()
{
  InputParameters params = GeneralPostprocessor::validParams();
  params += SCMAssemblyInterface::validParams();
  params.addRequiredParam<VariableName>("variable", "Variable you want the value of");
  params.addRequiredParam<Real>("height", "Axial location of point [m]");
  params.addRequiredParam<unsigned int>("index", "Index of subchannel");
  params.addClassDescription(
      "Prints out a user selected value of a specified subchannel at a user selected axial height");
  return params;
}

SubChannelPointValue::SubChannelPointValue(const InputParameters & parameters)
  : GeneralPostprocessor(parameters),
    SCMAssemblyInterface(this),
    _mesh(SCM::getConstMesh<SubChannelMesh>(_fe_problem.mesh())),
    _height(getParam<Real>("height")),
    _i_ch(getParam<unsigned int>("index")),
    _variable(getParam<VariableName>("variable")),
    _value(0)
{
  // getNumOfChannels() is zero off rank 0, so every rank checks against the rank 0 count
  auto n_channels = _mesh.getNumOfChannels(_scm_assembly);
  _communicator.broadcast(n_channels);
  if (_i_ch >= n_channels)
    paramError("index", "is out of range; valid subchannel indices are 0 to ", n_channels - 1, ".");
  // The last grid point is accumulated from cell widths, so it can differ from the configured
  // outlet height by roundoff
  const auto & z_grid = _mesh.getZGrid(_scm_assembly);
  if (MooseUtils::absoluteFuzzyLessThan(_height, z_grid.front()) ||
      MooseUtils::absoluteFuzzyGreaterThan(_height, z_grid.back()))
    paramError("height",
               _height,
               " is outside the axial extent of the mesh, ",
               z_grid.front(),
               " to ",
               z_grid.back(),
               ".");
  std::tie(_iz, _weight) = _mesh.getAxialInterpolation(_height, _scm_assembly);
}

void
SubChannelPointValue::execute()
{
  // Creating a solution handle is collective, so it must happen on every processor
  const auto soln = SolutionHandle(_fe_problem.getVariable(0, _variable));
  // The subchannel solution is only available on processor 0
  if (processor_id() != 0)
    return;
  _value = soln.interpolate(_mesh.getChannelNode(_i_ch, _iz, _scm_assembly),
                            _mesh.getChannelNode(_i_ch, _iz + 1, _scm_assembly),
                            _weight);
}

void
SubChannelPointValue::finalize()
{
  _communicator.broadcast(_value);
}

Real
SubChannelPointValue::getValue() const
{
  return _value;
}
