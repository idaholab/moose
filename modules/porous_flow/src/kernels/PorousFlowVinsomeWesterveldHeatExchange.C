//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "PorousFlowVinsomeWesterveldHeatExchange.h"

#include "MooseVariable.h"

registerMooseObject("PorousFlowApp", PorousFlowVinsomeWesterveldHeatExchange);

InputParameters
PorousFlowVinsomeWesterveldHeatExchange::validParams()
{
  InputParameters params = Kernel::validParams();
  params.set<MultiMooseEnum>("vector_tags") = "time";
  params.set<MultiMooseEnum>("matrix_tags") = "system time";
  params.addRequiredRangeCheckedParam<Real>(
      "matrix_volumetric_heat_capacity",
      "matrix_volumetric_heat_capacity >= 0",
      "Volumetric heat capacity of the matrix adjacent to the fracture (density times specific "
      "heat capacity), J/m^3/K.  This must be consistent with the matrix_thermal_diffusivity "
      "given to PorousFlowPorosityVinsomeWesterveld: thermal conductivity = diffusivity times "
      "volumetric heat capacity");
  params.addRangeCheckedParam<Real>(
      "number_of_faces",
      2.0,
      "number_of_faces >= 0",
      "Number of fracture faces that exchange heat with the matrix.  This is 2 for a fracture "
      "inside the matrix, and 1 if the model contains only one side of a symmetric fracture");
  params.addRequiredParam<UserObjectName>(
      "PorousFlowDictator", "The UserObject that holds the list of PorousFlow variable names.");
  params.set<bool>("use_displaced_mesh") = false;
  params.suppressParameter<bool>("use_displaced_mesh");
  params.addClassDescription(
      "Conductive heat exchange between a lower-dimensional fracture and the adjacent matrix, "
      "number_of_faces * matrix_volumetric_heat_capacity * d(I)/dt, where I is the matrix heat "
      "content computed by PorousFlowPorosityVinsomeWesterveld using the method of Vinsome and "
      "Westerveld (1980).  It is lumped to the nodes");
  return params;
}

PorousFlowVinsomeWesterveldHeatExchange::PorousFlowVinsomeWesterveldHeatExchange(
    const InputParameters & parameters)
  : PorousFlowLumpedKernelBase(parameters),
    _dictator(getUserObject<PorousFlowDictator>("PorousFlowDictator")),
    _var_is_porflow_var(_dictator.isPorousFlowVariable(_var.number())),
    _rho_c(getParam<Real>("matrix_volumetric_heat_capacity")),
    _num_faces(getParam<Real>("number_of_faces")),
    _heat_content(getMaterialProperty<Real>("PorousFlow_vw_heat_content_nodal")),
    _heat_content_old(getMaterialPropertyOld<Real>("PorousFlow_vw_heat_content_nodal")),
    _dheat_content_dvar(
        getMaterialProperty<std::vector<Real>>("dPorousFlow_vw_heat_content_nodal_dvar"))
{
}

Real
PorousFlowVinsomeWesterveldHeatExchange::computeQpResidual()
{
  // The heat flowing from the matrix into the fracture is -num_faces * rho_c * dI/dt.  It is a
  // source in the fracture energy equation, so it enters the residual with a positive sign of
  // num_faces * rho_c * dI/dt: cooling of the matrix (I decreasing) heats the fracture.
  return _test[_i][_qp] * _num_faces * _rho_c * (_heat_content[_i] - _heat_content_old[_i]) / _dt;
}

Real
PorousFlowVinsomeWesterveldHeatExchange::computeQpJacobian()
{
  // If the variable is not a PorousFlow variable (very unusual), the diag Jacobian terms are 0
  if (!_var_is_porflow_var)
    return 0.0;
  return computeQpJac(_dictator.porousFlowVariableNum(_var.number()));
}

Real
PorousFlowVinsomeWesterveldHeatExchange::computeQpOffDiagJacobian(unsigned int jvar)
{
  // If the variable is not a PorousFlow variable, the OffDiag Jacobian terms are 0
  if (_dictator.notPorousFlowVariable(jvar))
    return 0.0;
  return computeQpJac(_dictator.porousFlowVariableNum(jvar));
}

Real
PorousFlowVinsomeWesterveldHeatExchange::computeQpJac(unsigned int pvar) const
{
  // The heat content is lumped to the nodes and depends only on the nodal temperature, so the
  // only non-zero terms are for _i == _j
  if (_i != _j)
    return 0.0;
  return _test[_i][_qp] * _num_faces * _rho_c * _dheat_content_dvar[_i][pvar] / _dt;
}
