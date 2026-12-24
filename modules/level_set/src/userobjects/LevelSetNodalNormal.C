//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "LevelSetNodalNormal.h"
#include "Assembly.h"
#include "AuxiliarySystem.h"
#include "MooseMesh.h"

#include "libmesh/numeric_vector.h"

registerMooseObject("LevelSetApp", LevelSetNodalNormal);

std::mutex LevelSetNodalNormal::_mutex;

InputParameters
LevelSetNodalNormal::validParams()
{
  InputParameters params = ElementUserObject::validParams();
  params.addClassDescription("Computes the interface normal at the nodes from a lumped L2 "
                             "projection of the gradient of a level set.");
  params.addRequiredCoupledVar("level_set", "The level set whose gradient gives the normal.");
  params.addRequiredParam<AuxVariableName>(
      "normal", "The LAGRANGE_VEC auxiliary variable the normal is stored in.");
  params.addParam<MooseEnum>(
      "normalization",
      MooseEnum("unit gradient_magnitude", "unit"),
      "How the projected gradient is scaled at each node: 'unit' to unit length, or "
      "'gradient_magnitude' by the projected gradient magnitude (Quezada de Luna et al., 2019).");
  // The normal is needed by the solve that follows
  params.set<ExecFlagEnum>("execute_on") = EXEC_TIMESTEP_BEGIN;
  return params;
}

LevelSetNodalNormal::LevelSetNodalNormal(const InputParameters & parameters)
  : ElementUserObject(parameters),
    _aux(_fe_problem.getAuxiliarySystem()),
    _normal(_aux.getVariable(_tid, getParam<AuxVariableName>("normal"))),
    _phi(_assembly.fePhi<RealVectorValue>(_normal.feType())),
    _grad_level_set(coupledGradient("level_set")),
    _unit(getParam<MooseEnum>("normalization") == "unit")
{
  // A lumped mass, used by gradient_magnitude, is positive only for linear Lagrange shape functions
  if (_normal.feType().family != LAGRANGE_VEC || _normal.order() != FIRST)
    paramError("normal", "The normal must be a first-order LAGRANGE_VEC variable.");
}

void
LevelSetNodalNormal::initialize()
{
  NumericVector<Number> & sln = _aux.solution();
  _aux.system().zero_variable(sln, _normal.number());
  sln.close();
  if (!_unit)
    _magnitude = sln.zero_clone();
}

void
LevelSetNodalNormal::execute()
{
  // The projection's right-hand side, the integral of the gradient against each shape function
  _aux.dofMap().dof_indices(_current_elem, _dof_indices, _normal.number());
  _local.resize(_dof_indices.size());
  for (const auto i : index_range(_dof_indices))
    for (const auto qp : make_range(_qrule->n_points()))
      _local(i) += _JxW[qp] * _coord[qp] * (_phi[i][qp] * _grad_level_set[qp]);

  // The integral of the gradient's magnitude against each shape function; each vector shape
  // function is a scalar one along a single axis, so the sum of its components is the scalar one
  if (!_unit)
  {
    _local_magnitude.resize(_dof_indices.size());
    for (const auto i : index_range(_dof_indices))
      for (const auto qp : make_range(_qrule->n_points()))
        _local_magnitude(i) += _JxW[qp] * _coord[qp] * _grad_level_set[qp].norm() *
                               (_phi[i][qp] * RealVectorValue(1, 1, 1));
  }

  // Hanging-node shares go to the constraining nodes (finalize interpolates the hanging nodes);
  // constraining rewrites the indices, so the magnitude gets its own copy
  const auto & dof_map = _aux.dofMap();
  if (!_unit)
  {
    _magnitude_dof_indices = _dof_indices;
    dof_map.constrain_element_vector(_local_magnitude, _magnitude_dof_indices, false);
  }
  dof_map.constrain_element_vector(_local, _dof_indices, false);

  std::scoped_lock lock(_mutex);
  _aux.solution().add_vector(_local, _dof_indices);
  if (!_unit)
    _magnitude->add_vector(_local_magnitude, _magnitude_dof_indices);
}

void
LevelSetNodalNormal::threadJoin(const UserObject & uo)
{
  // Every thread adds its elements' share of the normal to the auxiliary solution itself, but
  // projects the gradient magnitude into its own vector
  if (!_unit)
  {
    auto & other = *cast_ref<const LevelSetNodalNormal &>(uo)._magnitude;
    other.close();
    _magnitude->close();
    _magnitude->add(other);
  }
}

void
LevelSetNodalNormal::finalize()
{
  // Dividing by the lumped mass would not change the direction, so for a unit normal the sums are
  // normalized directly
  NumericVector<Number> & sln = _aux.solution();
  sln.close();
  if (!_unit)
    _magnitude->close();

  const auto sys = _aux.number();
  const auto var = _normal.number();
  for (const auto & node : _mesh.getMesh().local_node_ptr_range())
  {
    const auto n_comp = node->n_comp(sys, var);
    if (n_comp == 0)
      continue;

    RealVectorValue n;
    for (const auto d : make_range(n_comp))
      n(d) = sln(node->dof_number(sys, var, d));
    n /= (_unit ? n.norm() : (*_magnitude)(node->dof_number(sys, var, 0))) +
         std::numeric_limits<Real>::epsilon();
    for (const auto d : make_range(n_comp))
      sln.set(node->dof_number(sys, var, d), n(d));
  }

  sln.close();
  _aux.dofMap().enforce_constraints_exactly(_aux.system(), &sln);
  _aux.system().update();
}
