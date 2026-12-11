//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "HeatConduction.h"
#include "MooseMesh.h"
#include "DisplacedProblem.h"

#include <algorithm>

registerMooseObjectAliased("HeatTransferApp", HeatConductionKernel, "HeatConduction");

InputParameters
HeatConductionKernel::validParams()
{
  InputParameters params = Diffusion::validParams();
  params.addClassDescription("Diffusive heat conduction term $-\\nabla\\cdot(k\\nabla T)$ of the "
                             "thermal energy conservation equation");
  params.addParam<MaterialPropertyName>(
      "diffusion_coefficient", "thermal_conductivity", "Property name of the thermal conductivity");
  params.deprecateParam("diffusion_coefficient", "thermal_conductivity", "07/01/2027");
  params.addParam<MaterialPropertyName>(
      "diffusion_coefficient_dT",
      "thermal_conductivity_dT",
      "Property name of the derivative of the thermal conductivity with respect to the variable");
  params.deprecateParam("diffusion_coefficient_dT", "thermal_conductivity_dT", "07/01/2027");
  params.set<bool>("use_displaced_mesh") = true;
  return params;
}

HeatConductionKernel::HeatConductionKernel(const InputParameters & parameters)
  : Diffusion(parameters),
    _thermal_conductivity(getMaterialProperty<Real>("thermal_conductivity")),
    _thermal_conductivity_dT(hasMaterialProperty<Real>("thermal_conductivity_dT")
                                 ? &getMaterialProperty<Real>("thermal_conductivity_dT")
                                 : NULL)
{
  // On the displaced mesh the residual depends on the displacements that move the mesh. The
  // displaced problem moves the mesh in the direction given by each displacement's position in
  // Mesh/displacements, so _disp_num is indexed the same way.
  if (_use_displaced_mesh)
  {
    for (const auto & disp_name : _fe_problem.getDisplacedProblem()->getDisplacementVarNames())
      if (_sys.hasVariable(disp_name))
      {
        auto & disp_var = _sys.getVariable(_tid, disp_name);
        _disp_num.push_back(disp_var.number());
        addMooseVariableDependency(&disp_var);
      }
      else
        _disp_num.push_back(libMesh::invalid_uint);
  }
}

Real
HeatConductionKernel::computeQpResidual()
{
  return _thermal_conductivity[_qp] * Diffusion::computeQpResidual();
}

Real
HeatConductionKernel::computeQpJacobian()
{
  Real jac = _thermal_conductivity[_qp] * Diffusion::computeQpJacobian();
  if (_thermal_conductivity_dT)
    jac += (*_thermal_conductivity_dT)[_qp] * _phi[_j][_qp] * Diffusion::computeQpResidual();
  return jac;
}

Real
HeatConductionKernel::computeQpOffDiagJacobian(const unsigned int jvar)
{
  const auto it = std::find(_disp_num.begin(), _disp_num.end(), jvar);
  if (it == _disp_num.end())
    return 0.0;
  const auto direction = std::distance(_disp_num.begin(), it);

  // Moving node j in this direction moves the quadrature point by _phi[_j] in that direction.
  // The current gradients change by -(grad v)_direction grad phi_j and the volume element by
  // (grad phi_j)_direction dV.
  const auto & grad_test = _grad_test[_i][_qp];
  const auto & grad_phi = _grad_phi[_j][_qp];
  const auto & grad_u = _grad_u[_qp];
  const Real flux = grad_test * grad_u;
  Real jac = flux * grad_phi(direction) - grad_test(direction) * (grad_phi * grad_u) -
             grad_u(direction) * (grad_test * grad_phi);

  // Derivative of the coordinate transformation factor, divided by the factor:
  // 2 pi r for RZ (d r / d x is the unit vector from the axis), 4 pi r^2 for RSPHERICAL.
  // The factor is zero at a quadrature point on the RZ axis or at the RSPHERICAL origin, which
  // only nodal quadrature rules have. There this ratio is undefined and is left out; for RZ that
  // drops the nonzero derivative 2 pi of the factor at that point.
  switch (_assembly.coordSystem())
  {
    case Moose::COORD_XYZ:
      break;

    case Moose::COORD_RZ:
    {
      // Vector from the axis to the quadrature point
      RealVectorValue radial;
      if (_mesh.usingGeneralAxisymmetricCoordAxes())
      {
        const auto & [origin, axis] =
            _mesh.getGeneralAxisymmetricCoordAxis(_current_elem->subdomain_id());
        const RealVectorValue from_origin = _q_point[_qp] - origin;
        radial = from_origin - (from_origin * axis) * axis;
      }
      else
      {
        const auto radial_coord = _mesh.getAxisymmetricRadialCoord();
        radial(radial_coord) = _q_point[_qp](radial_coord);
      }
      if (radial.norm_sq() > 0)
        jac += flux * _phi[_j][_qp] * radial(direction) / radial.norm_sq();
      break;
    }

    case Moose::COORD_RSPHERICAL:
      if (direction == 0 && _q_point[_qp](0) != 0)
        jac += flux * _phi[_j][_qp] * 2.0 / _q_point[_qp](0);
      break;
  }

  return _thermal_conductivity[_qp] * jac;
}
