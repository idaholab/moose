//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "MortarNodalFrames.h"
#include "AutomaticMortarGeneration.h"
#include "MooseLagrangeHelpers.h"
#include "MooseVariableFE.h"
#include "SystemBase.h"

#include "libmesh/dof_map.h"
#include "libmesh/fe_interface.h"

namespace Moose
{
namespace Mortar
{
void
addNodalSolnDerivatives(const DofMap & dof_map,
                        const Elem & elem,
                        const unsigned int node_index,
                        const unsigned int var_num,
                        const unsigned int direction,
                        ADPoint & point)
{
  const auto & fe_type = dof_map.variable_type(var_num);
  mooseAssert(fe_type.family == LAGRANGE,
              "Only LAGRANGE displacements displace nodes without degrees of freedom");
  std::vector<dof_id_type> dof_indices;
  dof_map.dof_indices(&elem, dof_indices, var_num);
  // nodal_soln is linear in the element degrees of freedom, so its value for a unit degree of
  // freedom is the derivative of the node position with respect to that degree of freedom
  std::vector<Number> unit_soln(dof_indices.size(), 0), nodal_soln;
  for (const auto j : index_range(dof_indices))
  {
    unit_soln[j] = 1;
    FEInterface::nodal_soln(elem.dim(), fe_type, &elem, unit_soln, nodal_soln);
    unit_soln[j] = 0;
    if (nodal_soln[node_index] != 0)
      Moose::derivInsert(point(direction).derivatives(), dof_indices[j], nodal_soln[node_index]);
  }
}

ADPoint
nodalCoordinate(
    const Elem & face,
    const unsigned int node_index,
    const SystemBase & sys,
    const std::vector<std::pair<unsigned int, unsigned short>> & disp_numbers_and_directions)
{
  const auto sys_num = sys.number();
  const Node & node = face.node_ref(node_index);
  // A lower-dimensional mortar face carries no displacement degrees of freedom, so the node is
  // displaced as a node of the interior parent. A surface element without one carries them itself.
  const Elem & dof_elem = face.interior_parent() ? *face.interior_parent() : face;
  ADPoint point = node;
  for (const auto & [var_num, direction] : disp_numbers_and_directions)
    if (node.n_dofs(sys_num, var_num))
      Moose::derivInsert(point(direction).derivatives(), node.dof_number(sys_num, var_num, 0), 1.);
    else if (sys.dofMap().variable(var_num).active_on_subdomain(dof_elem.subdomain_id()))
      addNodalSolnDerivatives(
          sys.dofMap(), dof_elem, dof_elem.get_node_index(&node), var_num, direction, point);
  return point;
}

ADPoint
nodalCoordinate(const Elem & face,
                const unsigned int node_index,
                const std::array<const MooseVariable *, 3> & disp_vars)
{
  const SystemBase * sys = nullptr;
  std::vector<std::pair<unsigned int, unsigned short>> disp_numbers_and_directions;
  for (const auto direction : index_range(disp_vars))
    if (const auto * const variable = disp_vars[direction])
    {
      mooseAssert(!sys || sys == &variable->sys(),
                  "The displacement variables must belong to the same system");
      sys = &variable->sys();
      disp_numbers_and_directions.emplace_back(variable->number(), direction);
    }
  mooseAssert(sys, "There must be at least one displacement variable");
  return nodalCoordinate(face, node_index, *sys, disp_numbers_and_directions);
}

bool
supportsNodalNormalDerivatives(const std::array<const MooseVariable *, 3> & disp_vars,
                               const SystemBase & sys)
{
  for (const auto * const variable : disp_vars)
    if (variable && (!variable->isNodal() || &variable->sys() != &sys))
      return false;
  return true;
}

void
checkNodalNormalDisplacements(const MooseBase & object,
                              const std::array<const MooseVariable *, 3> & disp_vars,
                              const std::array<std::string, 3> & param_names,
                              const SystemBase & sys)
{
  for (const auto component : index_range(disp_vars))
    if (const auto * const variable = disp_vars[component])
    {
      if (!variable->isNodal())
        object.paramError(param_names[component],
                          "Nodal-normal derivatives require a nodal displacement variable.");
      if (&variable->sys() != &sys)
        object.paramError(param_names[component],
                          "Nodal-normal derivatives require displacement variables in the "
                          "nonlinear system assembled by this contact object.");
    }
}

const ADRealVectorValue &
ADNodalFrames::normal(const AutomaticMortarGeneration & amg,
                      const Node & node,
                      const Point & stored_normal,
                      const bool do_derivatives)
{
  if (const auto it = _normals.find(&node); it != _normals.end())
    return it->second;

  if (!do_derivatives)
    return _normals.emplace(&node, stored_normal).first->second;

  amg.computeADNodalNormals([this](const Elem & face, const unsigned int node_index)
                            { return nodalCoordinate(face, node_index, _disp_vars); },
                            _normals);
  return libmesh_map_find(_normals, &node);
}

const std::array<ADRealVectorValue, 2> &
ADNodalFrames::tangents(const AutomaticMortarGeneration & amg,
                        const Node & node,
                        const Point & stored_normal,
                        const bool do_derivatives)
{
  auto it = _tangents.find(&node);
  if (it == _tangents.end())
    it = _tangents
             .emplace(&node,
                      Moose::Mortar::nodalTangents(normal(amg, node, stored_normal, do_derivatives),
                                                   amg.dim()))
             .first;
  return it->second;
}

std::vector<ADRealVectorValue>
ADNodalFrames::interpolatedNormals(const AutomaticMortarGeneration & amg,
                                   const Elem & secondary_elem,
                                   const std::vector<Point> & xi_pts,
                                   const std::vector<Point> & stored_normals,
                                   const bool do_derivatives)
{
  mooseAssert(xi_pts.size() == stored_normals.size(),
              "There must be one stored normal per reference point.");
  if (!do_derivatives)
    return {stored_normals.begin(), stored_normals.end()};

  const auto stored_nodal_normals = amg.getNodalNormals(secondary_elem);
  const auto mortar_dim = secondary_elem.dim();
  std::vector<ADRealVectorValue> normals(xi_pts.size());
  for (const auto n : make_range(secondary_elem.n_nodes()))
  {
    const auto & nodal_normal =
        normal(amg, secondary_elem.node_ref(n), stored_nodal_normals[n], do_derivatives);
    for (const auto qp : index_range(xi_pts))
    {
      const auto phi =
          (mortar_dim == 1)
              ? Moose::fe_lagrange_1D_shape(secondary_elem.default_order(), n, xi_pts[qp](0))
              : Moose::fe_lagrange_2D_shape(secondary_elem.type(),
                                            secondary_elem.default_order(),
                                            n,
                                            cast_ref<const TypeVector<Real> &>(xi_pts[qp]));
      normals[qp] += phi * nodal_normal;
    }
  }

  // getNormals() flips the interpolated normals of a periodic interface. Matching the stored
  // values keeps the residual unchanged whichever convention the interface uses.
  for (const auto qp : index_range(normals))
    if (MetaPhysicL::raw_value(normals[qp]) * stored_normals[qp] < 0)
      normals[qp] *= -1;

  return normals;
}

void
ADNodalFrames::clear()
{
  _normals.clear();
  _tangents.clear();
}
}
}
