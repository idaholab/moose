//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "QuadSubChannelNormalSliceValues.h"
#include "SolutionHandle.h"
#include "FEProblemBase.h"
#include "SCM.h"

registerMooseObject("SubChannelApp", QuadSubChannelNormalSliceValues);

InputParameters
QuadSubChannelNormalSliceValues::validParams()
{
  InputParameters params = FileOutput::validParams();
  params += SCMAssemblyInterface::validParams();
  params.addRequiredParam<VariableName>("variable", "Variable you want the value of");
  params.addRequiredParam<Real>("height", "Axial location of normal slice [m]");
  params.addClassDescription("Prints out a user selected value at a user selected axial height in "
                             "a matrix format to be used for post-processing");
  params.suppressParameter<bool>("append_date");
  params.suppressParameter<std::string>("append_date_format");
  params.suppressParameter<unsigned int>("padding");
  params.suppressParameter<std::vector<std::string>>("output_if_base_contains");
  return params;
}

QuadSubChannelNormalSliceValues::QuadSubChannelNormalSliceValues(const InputParameters & parameters)
  : FileOutput(parameters),
    SCMAssemblyInterface(this),
    _mesh(SCM::getConstMesh<QuadSubChannelMesh>(*_mesh_ptr)),
    _variable(getParam<VariableName>("variable")),
    _height(getParam<Real>("height"))
{
  const auto & z_grid = _mesh.getZGrid(_scm_assembly);
  if (MooseUtils::absoluteFuzzyLessThan(_height, z_grid.front()))
    paramError("height", _height, " is below the inlet of the mesh at ", z_grid.front(), ".");
  std::tie(_iz, _weight) = _mesh.getAxialInterpolation(_height, _scm_assembly);
  _exit_value.resize(_mesh.getNy(_scm_assembly), _mesh.getNx(_scm_assembly));
}

void
QuadSubChannelNormalSliceValues::output()
{
  // Accessing new solution handles should be done in parallel
  auto val_soln = SolutionHandle(_problem_ptr->getVariable(0, _variable));
  // Only the rank that owns the assembly holds its solution
  if (!ownsSCMAssembly())
    return;
  const auto nx = _mesh.getNx(_scm_assembly);
  for (const auto i_ch : make_range(_mesh.getNumOfChannels(_scm_assembly)))
  {
    const auto * node_in = _mesh.getChannelNode(i_ch, _iz, _scm_assembly);
    const auto * node_out = _mesh.getChannelNode(i_ch, _iz + 1, _scm_assembly);
    const unsigned int i = i_ch / nx;     // row
    const unsigned int j = i_ch - i * nx; // column
    _exit_value(i, j) = val_soln.interpolate(node_in, node_out, _weight);
  }

  std::ofstream myfile;
  myfile.open(_file_base, std::ofstream::trunc);
  // Header row with the variable name once per column, so that CSV readers see every row as data
  for (const auto j : make_range(nx))
    myfile << (j ? "," : "") << _variable;
  myfile << "\n";
  const Eigen::IOFormat csv_format(Eigen::StreamPrecision, Eigen::DontAlignCols, ",", "\n");
  myfile << std::setprecision(10) << std::fixed << _exit_value.format(csv_format) << "\n";
  myfile.close();
}
