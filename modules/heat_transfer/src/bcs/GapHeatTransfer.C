//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "GapHeatTransfer.h"

// MOOSE includes
#include "AddVariableAction.h"
#include "Assembly.h"
#include "MooseMesh.h"
#include "MooseVariable.h"
#include "PenetrationLocator.h"
#include "SystemBase.h"
#include "GhostBoundary.h"

#include "libmesh/fe_interface.h"
#include "libmesh/fe_map.h"
#include "libmesh/string_to_enum.h"

registerMooseObject("HeatTransferApp", GapHeatTransfer);

InputParameters
GapHeatTransfer::validParams()
{
  InputParameters params = IntegratedBC::validParams();
  params.addClassDescription("Transfers heat across a gap between two "
                             "surfaces dependent on the gap geometry specified.");
  params.addParam<std::string>(
      "appended_property_name", "", "Name appended to material properties to make them unique");

  // Common
  params.addParam<Real>("min_gap", 1.0e-6, "A minimum gap size");
  params.addParam<Real>("max_gap", 1.0e6, "A maximum gap size");
  params.addRangeCheckedParam<unsigned int>(
      "min_gap_order", 0, "min_gap_order<=1", "Order of the Taylor expansion below min_gap");

  // Deprecated parameter
  MooseEnum coord_types("default XYZ cyl", "default");
  params.addDeprecatedParam<MooseEnum>(
      "coord_type",
      coord_types,
      "Gap calculation type (default or XYZ).",
      "The functionality of this parameter is replaced by 'gap_geometry_type'.");

  MooseEnum gap_geom_types("PLATE CYLINDER SPHERE");
  params.addParam<MooseEnum>("gap_geometry_type",
                             gap_geom_types,
                             "Gap calculation type. Choices are: " + gap_geom_types.getRawNames());

  params.addParam<RealVectorValue>("cylinder_axis_point_1",
                                   "Start point for line defining cylindrical axis");
  params.addParam<RealVectorValue>("cylinder_axis_point_2",
                                   "End point for line defining cylindrical axis");
  params.addParam<RealVectorValue>("sphere_origin", "Origin for sphere geometry");

  // Quadrature based
  params.addParam<bool>("quadrature",
                        false,
                        "Whether or not to do Quadrature point based gap heat "
                        "transfer.  If this is true then gap_distance and "
                        "gap_temp should NOT be provided (and will be "
                        "ignored) however paired_boundary IS then required.");
  params.addParam<BoundaryName>("paired_boundary", "The boundary to be penetrated");

  MooseEnum orders(AddVariableAction::getNonlinearVariableOrders());
  params.addParam<MooseEnum>("order", orders, "The finite element order");

  params.addParam<bool>(
      "warnings", false, "Whether to output warning messages concerning nodes not being found");

  params.addCoupledVar(
      "displacements",
      "The displacements appropriate for the simulation geometry and coordinate system");
  params.addCoupledVar("gap_conductivity_function_variable",
                       "Variable used as the argument of the gap conductivity function");

  // Node based options
  params.addCoupledVar("gap_distance", "Distance across the gap");
  params.addCoupledVar("gap_temp", "Temperature on the other side of the gap");

  params.addRelationshipManager(
      "GhostBoundary",
      Moose::RelationshipManagerType::GEOMETRIC,
      [](const InputParameters & obj_params, InputParameters & rm_params)
      {
        auto & boundary = rm_params.set<std::vector<BoundaryName>>("boundary");
        boundary = obj_params.get<std::vector<BoundaryName>>("boundary");
        boundary.push_back(obj_params.get<BoundaryName>("paired_boundary"));
      });

  return params;
}

GapHeatTransfer::GapHeatTransfer(const InputParameters & parameters)
  : IntegratedBC(parameters),
    _gap_geometry_type(declareRestartableData<GapConductance::GAP_GEOMETRY>("gap_geometry_type",
                                                                            GapConductance::PLATE)),
    _quadrature(getParam<bool>("quadrature")),
    _secondary_flux(!_quadrature ? &_sys.getVector("secondary_flux") : NULL),
    _gap_conductance(getMaterialProperty<Real>("gap_conductance" +
                                               getParam<std::string>("appended_property_name"))),
    _gap_conductance_dT(getMaterialProperty<Real>(
        "gap_conductance" + getParam<std::string>("appended_property_name") + "_dT")),
    _gap_conductance_dTgap(getOptionalMaterialProperty<Real>(
        "gap_conductance" + getParam<std::string>("appended_property_name") + "_dTgap")),
    _gap_conductance_ddistance(getOptionalMaterialProperty<Real>(
        "gap_conductance" + getParam<std::string>("appended_property_name") + "_ddistance")),
    _gap_conductance_dpoint(getOptionalMaterialProperty<RealGradient>(
        "gap_conductance" + getParam<std::string>("appended_property_name") + "_dpoint")),
    _gap_conductance_dfunction_variable(getOptionalMaterialProperty<Real>(
        "gap_conductance" + getParam<std::string>("appended_property_name") +
        "_dfunction_variable")),
    _gap_conductivity_function_variable_number(isCoupled("gap_conductivity_function_variable")
                                                   ? coupled("gap_conductivity_function_variable")
                                                   : libMesh::invalid_uint),
    _min_gap(getParam<Real>("min_gap")),
    _min_gap_order(getParam<unsigned int>("min_gap_order")),
    _max_gap(getParam<Real>("max_gap")),
    _gap_temp(0),
    _gap_distance(std::numeric_limits<Real>::max()),
    _edge_multiplier(1.0),
    _has_info(false),
    _disp_vars(3, libMesh::invalid_uint),
    _jvar_phi(nullptr),
    _jvar_grad_phi(nullptr),
    _gap_distance_value(_quadrature ? _zero : coupledValue("gap_distance")),
    _gap_temp_value(_quadrature ? _zero : coupledValue("gap_temp")),
    _penetration_locator(
        !_quadrature ? NULL
                     : &getQuadraturePenetrationLocator(
                           parameters.get<BoundaryName>("paired_boundary"),
                           getParam<std::vector<BoundaryName>>("boundary")[0],
                           Utility::string_to_enum<Order>(parameters.get<MooseEnum>("order")))),
    _warnings(getParam<bool>("warnings")),
    _p1(declareRestartableData<Point>("cylinder_axis_point_1", Point(0, 1, 0))),
    _p2(declareRestartableData<Point>("cylinder_axis_point_2", Point(0, 0, 0))),
    _pinfo(nullptr),
    _secondary_side_phi(nullptr),
    _secondary_side(nullptr),
    _secondary_j(0),
    _has_projection_derivative(false)
{
  if (isParamValid("displacements"))
  {
    // modern parameter scheme for displacements
    for (unsigned int i = 0; i < coupledComponents("displacements"); ++i)
      _disp_vars[i] = coupled("displacements", i);
  }

  if (_quadrature)
  {
    if (!parameters.isParamValid("paired_boundary"))
      mooseError(std::string("No 'paired_boundary' provided for ") + _name);
  }
  else
  {
    if (!isCoupled("gap_distance"))
      mooseError(std::string("No 'gap_distance' provided for ") + _name);

    if (!isCoupled("gap_temp"))
      mooseError(std::string("No 'gap_temp' provided for ") + _name);
  }
}

void
GapHeatTransfer::initialSetup()
{
  std::set<SubdomainID> subdomain_ids;

  for (const auto & bnd_elem : *_mesh.getBoundaryElementRange())
  {
    Elem * elem = bnd_elem->_elem;
    subdomain_ids.insert(elem->subdomain_id());
  }

  if (subdomain_ids.empty())
    mooseError("No boundary elements found");

  Moose::CoordinateSystemType coord_system = _fe_problem.getCoordSystem(*subdomain_ids.begin());

  for (auto sid : subdomain_ids)
    if (_fe_problem.getCoordSystem(sid) != coord_system)
      mooseError("The GapHeatTransfer model requires all boundary elements to have the same "
                 "coordinate system.");

  GapConductance::setGapGeometryParameters(
      _pars, coord_system, _fe_problem.getAxisymmetricRadialCoord(), _gap_geometry_type, _p1, _p2);
}

Real
GapHeatTransfer::computeQpResidual()
{
  computeGapValues();

  if (!_has_info)
    return 0.0;

  Real grad_t = (_u[_qp] - _gap_temp) * _edge_multiplier * _gap_conductance[_qp];

  // This is keeping track of this residual contribution so it can be used as the flux on the other
  // side of the gap.
  if (!_quadrature)
  {
    Threads::spin_mutex::scoped_lock lock(Threads::spin_mutex);
    const Real secondary_flux = computeSecondaryFluxContribution(grad_t);
    _secondary_flux->add(_var.dofIndices()[_i], secondary_flux);
  }

  return _test[_i][_qp] * grad_t;
}

Real
GapHeatTransfer::computeSecondaryFluxContribution(Real grad_t)
{
  return _coord[_qp] * _JxW[_qp] * _test[_i][_qp] * grad_t;
}

void
GapHeatTransfer::computeJacobian()
{
  prepareMatrixTag(_assembly, _var.number(), _var.number());

  for (_qp = 0; _qp < _qrule->n_points(); _qp++)
  {
    // compute this up front because it only depends on the quadrature point
    computeGapValues();

    for (_i = 0; _i < _test.size(); _i++)
      for (_j = 0; _j < _phi.size(); _j++)
        _local_ke(_i, _j) += _JxW[_qp] * _coord[_qp] * computeQpJacobian();

    // Ok now do the contribution from the secondary side
    if (_quadrature && _has_info)
    {
      std::vector<dof_id_type> secondary_side_dof_indices;

      _sys.dofMap().dof_indices(_secondary_side, secondary_side_dof_indices, _var.number());

      DenseMatrix<Number> K_secondary(_var.dofIndices().size(), secondary_side_dof_indices.size());

      mooseAssert(
          _secondary_side_phi->size() == secondary_side_dof_indices.size(),
          "The number of shapes does not match the number of dof indices on the secondary elem");

      for (_i = 0; _i < _test.size(); _i++)
        for (_secondary_j = 0;
             _secondary_j < static_cast<unsigned int>(secondary_side_dof_indices.size());
             ++_secondary_j)
          K_secondary(_i, _secondary_j) += _JxW[_qp] * _coord[_qp] * computeSecondaryQpJacobian();

      addJacobian(_subproblem.assembly(_tid, _sys.number()),
                  K_secondary,
                  _var.dofIndices(),
                  secondary_side_dof_indices,
                  _var.scalingFactor());
    }
  }

  accumulateTaggedLocalMatrix();

  if (_has_diag_save_in)
  {
    unsigned int rows = _local_ke.m();
    DenseVector<Number> diag(rows);
    for (unsigned int i = 0; i < rows; i++)
      diag(i) = _local_ke(i, i);

    Threads::spin_mutex::scoped_lock lock(Threads::spin_mtx);
    for (unsigned int i = 0; i < _diag_save_in.size(); i++)
      _diag_save_in[i]->sys().solution().add_vector(diag, _diag_save_in[i]->dofIndices());
  }
}

void
GapHeatTransfer::computeOffDiagJacobian(const unsigned int jvar_num)
{
  if (jvar_num == _var.number())
  {
    computeJacobian();
    return;
  }

  const auto & jvar = getVariable(jvar_num);

  const auto component_it = std::find(_disp_vars.begin(), _disp_vars.end(), jvar_num);
  const bool is_displacement = component_it != _disp_vars.end();
  const auto * const jvar_fe = dynamic_cast<const MooseVariable *>(&jvar);
  // This object only couples to scalar finite element variables
  if (!jvar_fe)
  {
    mooseAssert(!is_displacement,
                "GapHeatTransfer displacement variables must be scalar finite element variables");
    return;
  }

  prepareMatrixTag(_assembly, _var.number(), jvar_num);

  _jvar_phi = &_assembly.phiFace(*jvar_fe);
  _jvar_grad_phi = &_assembly.gradPhiFace(*jvar_fe);
  const auto phi_size = jvar.dofIndices().size();

  for (_qp = 0; _qp < _qrule->n_points(); _qp++)
  {
    // compute this up front because it only depends on the quadrature point
    computeGapValues();
    if (_quadrature && _has_info && is_displacement)
      computeProjectionDerivativeData();

    for (_i = 0; _i < _test.size(); _i++)
      for (_j = 0; _j < phi_size; _j++)
        _local_ke(_i, _j) += _JxW[_qp] * _coord[_qp] * computeQpOffDiagJacobian(jvar_num);

    // Ok now do the contribution from the secondary side
    if (_quadrature && _has_info && is_displacement)
    {
      std::vector<dof_id_type> secondary_side_dof_indices;

      _sys.dofMap().dof_indices(_secondary_side, secondary_side_dof_indices, jvar_num);

      DenseMatrix<Number> K_secondary(_var.dofIndices().size(), secondary_side_dof_indices.size());

      mooseAssert(FEInterface::n_shape_functions(jvar.feType(), _secondary_side) ==
                      secondary_side_dof_indices.size(),
                  "The number of shapes does not match the number of displacement dof indices on "
                  "the secondary elem");

      for (_i = 0; _i < _test.size(); _i++)
        for (_secondary_j = 0;
             _secondary_j < static_cast<unsigned int>(secondary_side_dof_indices.size());
             ++_secondary_j)
          K_secondary(_i, _secondary_j) +=
              _JxW[_qp] * _coord[_qp] * computeSecondaryQpOffDiagJacobian(jvar_num);

      addJacobian(_subproblem.assembly(_tid, _sys.number()),
                  K_secondary,
                  _var.dofIndices(),
                  secondary_side_dof_indices,
                  _var.scalingFactor());
    }
  }

  accumulateTaggedLocalMatrix();
}

Real
GapHeatTransfer::computeQpJacobian()
{
  if (!_has_info)
    return 0.0;

  const Real function_variable_derivative =
      _gap_conductivity_function_variable_number == _var.number() &&
              _gap_conductance_dfunction_variable
          ? _gap_conductance_dfunction_variable[_qp]
          : 0.0;
  return _test[_i][_qp] *
         ((_u[_qp] - _gap_temp) * _edge_multiplier *
              (_gap_conductance_dT[_qp] + function_variable_derivative) +
          _edge_multiplier * _gap_conductance[_qp]) *
         _phi[_j][_qp];
}

Real
GapHeatTransfer::computeSecondaryQpJacobian()
{
  return _test[_i][_qp] * gapTemperatureFluxDerivative() * (*_secondary_side_phi)[_secondary_j][0];
}

Real
GapHeatTransfer::gapTemperatureFluxDerivative() const
{
  const Real conductance_dTgap =
      _gap_conductance_dTgap ? _gap_conductance_dTgap[_qp] : _gap_conductance_dT[_qp];
  return (_u[_qp] - _gap_temp) * _edge_multiplier * conductance_dTgap -
         _edge_multiplier * _gap_conductance[_qp];
}

Real
GapHeatTransfer::computeQpOffDiagJacobian(unsigned jvar)
{
  if (!_has_info)
    return 0.0;

  Real jacobian = 0.0;
  if (jvar == _gap_conductivity_function_variable_number)
  {
    const Real conductance_derivative =
        _gap_conductance_dfunction_variable ? _gap_conductance_dfunction_variable[_qp] : 0.0;
    jacobian += _test[_i][_qp] * (_u[_qp] - _gap_temp) * _edge_multiplier * conductance_derivative *
                (*_jvar_phi)[_j][_qp];
  }

  const auto component_it = std::find(_disp_vars.begin(), _disp_vars.end(), jvar);
  if (component_it == _disp_vars.end())
    return jacobian;

  const unsigned int component = std::distance(_disp_vars.begin(), component_it);
  if (!_quadrature)
  {
    const Real adjusted_length = gapLength();
    const Real gap_length_derivative = dgapLength(-_normals[_qp](component));
    const Real conductance_derivative =
        -_gap_conductance[_qp] *
        GapConductance::gapAttenuation(adjusted_length, _min_gap, _min_gap_order) *
        gap_length_derivative;
    return jacobian + _test[_i][_qp] * (_u[_qp] - _gap_temp) * _edge_multiplier *
                          conductance_derivative * (*_jvar_phi)[_j][_qp];
  }

  const Real phi = (*_jvar_phi)[_j][_qp];
  const RealGradient & grad_phi = (*_jvar_grad_phi)[_j][_qp];
  const Real distance_derivative = _distance_direction(component) * phi;
  const Real conductance_ddistance =
      _gap_conductance_ddistance ? _gap_conductance_ddistance[_qp] : 0.0;
  const RealGradient conductance_dpoint =
      _gap_conductance_dpoint ? _gap_conductance_dpoint[_qp] : RealGradient();
  const Real gap_temperature_derivative =
      gapTemperatureDisplacementDerivative(component, phi, Point(), true);
  const Real temperature_difference = _u[_qp] - _gap_temp;
  const Real flux_derivative =
      gap_temperature_derivative * gapTemperatureFluxDerivative() +
      temperature_difference * _edge_multiplier *
          (conductance_ddistance * distance_derivative + conductance_dpoint(component) * phi);
  const Real flux = temperature_difference * _edge_multiplier * _gap_conductance[_qp];

  return jacobian + _test[_i][_qp] * (flux_derivative + flux * integrationMeasureDerivative(
                                                                   component, phi, grad_phi));
}

Real
GapHeatTransfer::computeSecondaryQpOffDiagJacobian(unsigned jvar)
{
  if (!_has_info)
    return 0.0;

  const auto component_it = std::find(_disp_vars.begin(), _disp_vars.end(), jvar);
  if (!_quadrature || component_it == _disp_vars.end())
    return 0.0;

  const unsigned int component = std::distance(_disp_vars.begin(), component_it);
  const FEType & fe_type = getVariable(jvar).feType();
  const Real phi =
      FEInterface::shape(fe_type, _secondary_side, _secondary_j, _pinfo->_closest_point_ref);
  Point dphi_reference;
  for (const auto reference_component : make_range(_secondary_side->dim()))
    dphi_reference(reference_component) = FEInterface::shape_deriv(
        fe_type, _secondary_side, _secondary_j, reference_component, _pinfo->_closest_point_ref);

  const Real distance_derivative = -_distance_direction(component) * phi;
  const Real conductance_ddistance =
      _gap_conductance_ddistance ? _gap_conductance_ddistance[_qp] : 0.0;
  const Real gap_temperature_derivative =
      gapTemperatureDisplacementDerivative(component, phi, dphi_reference, false);
  const Real temperature_difference = _u[_qp] - _gap_temp;
  const Real flux_derivative =
      gap_temperature_derivative * gapTemperatureFluxDerivative() +
      temperature_difference * _edge_multiplier * conductance_ddistance * distance_derivative;

  return _test[_i][_qp] * flux_derivative;
}

void
GapHeatTransfer::computeProjectionDerivativeData()
{
  // The signed gap distance is negative for an open gap, and its gradient with respect to the
  // quadrature point is the unit separation vector scaled by that sign. When the surfaces touch,
  // the separation vanishes and the gradient is the limit -normal from either side. Below the
  // libMesh geometric TOLERANCE the direction of the separation vector is not reliable, so the
  // normal is used.
  const Point separation = _q_point[_qp] - _pinfo->_closest_point;
  _distance_direction = separation.norm() > TOLERANCE
                            ? std::copysign(1.0, _gap_distance) * separation.unit()
                            : -_pinfo->_normal;

  // The closest point is held at the edge or vertex of the paired face when the projection falls
  // outside of it, and a one-dimensional mesh pairs with a node. In both cases the paired
  // temperature does not depend on the projection
  const unsigned int dimension = _secondary_side->dim();
  _has_projection_derivative = _pinfo->_off_edge_nodes.empty() && dimension > 0;
  if (!_has_projection_derivative)
    return;

  // Differentiating the closest-point condition (x - Y(xi)) . dY/dxi_alpha = 0 gives
  // [g_alpha_beta - (x - Y) . d2Y/dxi_alpha dxi_beta] dxi_beta = rhs_alpha
  const FEFamily mapping_family = FEMap::map_fe_type(*_secondary_side);
  const FEType mapping_type(_secondary_side->default_order(), mapping_family);
  _projection_tangents.assign(dimension, RealGradient());
  std::vector<std::vector<RealGradient>> second_derivatives(dimension,
                                                            std::vector<RealGradient>(dimension));
  for (const auto node : _secondary_side->node_index_range())
  {
    const Point & node_point = _secondary_side->point(node);
    for (const auto alpha : make_range(dimension))
    {
      const Real derivative = FEInterface::shape_deriv(
          mapping_type, _secondary_side, node, alpha, _pinfo->_closest_point_ref);
      _projection_tangents[alpha].add_scaled(node_point, derivative);
      for (const auto beta : make_range(dimension))
      {
        // libMesh orders the second derivatives on a face as xi-xi, xi-eta, eta-eta
        const unsigned int second_index = alpha == beta ? (alpha == 0 ? 0 : 2) : 1;
        const Real second_derivative = FEInterface::shape_second_deriv(
            mapping_type, _secondary_side, node, second_index, _pinfo->_closest_point_ref);
        second_derivatives[alpha][beta].add_scaled(node_point, second_derivative);
      }
    }
  }

  _projection_jacobian.resize(dimension, dimension);
  for (const auto alpha : make_range(dimension))
    for (const auto beta : make_range(dimension))
      _projection_jacobian(alpha, beta) = _projection_tangents[alpha] * _projection_tangents[beta] -
                                          separation * second_derivatives[alpha][beta];

  _reference_temperature_gradient.zero();
  std::vector<dof_id_type> temperature_dof_indices;
  _sys.dofMap().dof_indices(_secondary_side, temperature_dof_indices, _var.number());
  for (const auto dof : index_range(temperature_dof_indices))
    for (const auto alpha : make_range(dimension))
      _reference_temperature_gradient(alpha) +=
          FEInterface::shape_deriv(
              _var.feType(), _secondary_side, dof, alpha, _pinfo->_closest_point_ref) *
          (*_sys.currentSolution())(temperature_dof_indices[dof]);
}

Real
GapHeatTransfer::gapTemperatureDisplacementDerivative(const unsigned int component,
                                                      const Real phi,
                                                      const Point & dphi_reference,
                                                      const bool displacing_secondary)
{
  if (!_has_projection_derivative)
    return 0.0;

  const unsigned int dimension = _projection_tangents.size();
  const Point separation = _q_point[_qp] - _pinfo->_closest_point;
  _projection_rhs.resize(dimension);
  for (const auto alpha : make_range(dimension))
  {
    if (displacing_secondary)
      _projection_rhs(alpha) = _projection_tangents[alpha](component) * phi;
    else
      _projection_rhs(alpha) = separation(component) * dphi_reference(alpha) -
                               _projection_tangents[alpha](component) * phi;
  }

  // The matrix is factored on the first solve at this quadrature point and reused afterwards
  _projection_jacobian.lu_solve(_projection_rhs, _projection_solution);

  Real derivative = 0.0;
  for (const auto alpha : make_range(dimension))
    derivative += _reference_temperature_gradient(alpha) * _projection_solution(alpha);
  return derivative;
}

Real
GapHeatTransfer::integrationMeasureDerivative(const unsigned int component,
                                              const Real phi,
                                              const RealGradient & grad_phi) const
{
  const RealGradient surface_gradient = grad_phi - _normals[_qp] * (_normals[_qp] * grad_phi);
  Real derivative = surface_gradient(component);

  const Moose::CoordinateSystemType coordinate_system =
      _mesh.getCoordSystem(_current_elem->subdomain_id());
  if (coordinate_system == Moose::COORD_RZ)
  {
    RealGradient radial_direction;
    if (_mesh.usingGeneralAxisymmetricCoordAxes())
    {
      const auto & axis = _mesh.getGeneralAxisymmetricCoordAxis(_current_elem->subdomain_id());
      const Point from_axis_origin = _q_point[_qp] - axis.first;
      const Point radial_vector = from_axis_origin - (from_axis_origin * axis.second) * axis.second;
      radial_direction = radial_vector.unit();
    }
    else
      radial_direction(_mesh.getAxisymmetricRadialCoord()) = 1.0;
    derivative += radial_direction(component) * phi * 2.0 * M_PI / _coord[_qp];
  }
  else if (coordinate_system == Moose::COORD_RSPHERICAL)
    derivative += 2.0 * phi / _q_point[_qp](0) * (component == 0);

  return derivative;
}

Real
GapHeatTransfer::gapLength() const
{
  if (_has_info)
    return GapConductance::gapLength(_gap_geometry_type, _radius, _r1, _r2, _max_gap);

  return 1.0;
}

Real
GapHeatTransfer::dgapLength(Real normalComponent) const
{
  const Real gap_L = gapLength();
  Real dgap = 0.0;

  if (_min_gap <= gap_L && gap_L <= _max_gap)
    dgap = normalComponent;

  return dgap;
}

void
GapHeatTransfer::computeGapValues()
{
  if (!_quadrature)
  {
    _has_info = true;
    _gap_temp = _gap_temp_value[_qp];
    _gap_distance = _gap_distance_value[_qp];
  }
  else
  {
    Node * qnode = _mesh.getQuadratureNode(_current_elem, _current_side, _qp);

    _gap_temp = 0.0;
    _gap_distance = std::numeric_limits<Real>::max();
    _has_info = false;
    _edge_multiplier = 1.0;

    if (auto it = _penetration_locator->_penetration_info.find(qnode->id());
        it != _penetration_locator->_penetration_info.end() && it->second)
    {
      _pinfo = it->second;
      _gap_distance = _pinfo->_distance;
      _has_info = true;

      _secondary_side = _pinfo->_side;
      _secondary_side_phi = &_pinfo->_side_phi;
      _gap_temp = _variable->getValue(_secondary_side, *_secondary_side_phi);

      Real tangential_tolerance = _penetration_locator->getTangentialTolerance();
      if (tangential_tolerance != 0.0)
      {
        _edge_multiplier = 1.0 - _pinfo->_tangential_distance / tangential_tolerance;
        if (_edge_multiplier < 0.0)
          _edge_multiplier = 0.0;
      }
    }
    else
    {
      _pinfo = nullptr;
      if (_warnings)
        mooseWarning("No gap value information found for node ",
                     qnode->id(),
                     " on processor ",
                     processor_id());
    }
  }

  GapConductance::computeGapRadii(
      _gap_geometry_type, _q_point[_qp], _p1, _p2, _gap_distance, _normals[_qp], _r1, _r2, _radius);
}
