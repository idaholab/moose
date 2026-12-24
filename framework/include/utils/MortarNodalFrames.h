//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "MooseTypes.h"
#include "ADReal.h"

#include "libmesh/vector_value.h"
#include "libmesh/point.h"

#include <array>
#include <string>
#include <unordered_map>
#include <vector>

class AutomaticMortarGeneration;
class MooseBase;
class SystemBase;
template <typename>
class MooseVariableFE;
typedef MooseVariableFE<Real> MooseVariable;
namespace libMesh
{
class DofMap;
class Elem;
class Node;
}

namespace Moose
{
namespace Mortar
{
/**
 * Add the derivatives of the position of a node of \p elem in \p direction with respect to the
 * degrees of freedom of the LAGRANGE displacement variable \p var_num, for a node without a degree
 * of freedom of that variable, such as a QUAD9 mid-edge node with FIRST order displacements.
 * DisplacedProblem moves such a node by the nodal_soln of the element degrees of freedom.
 * @param dof_map The degree of freedom map of the system of \p var_num
 * @param elem An element with the degrees of freedom of \p var_num that contains the node
 * @param node_index The local index of the node in \p elem
 * @param var_num The displacement variable number
 * @param direction The displacement direction of \p var_num
 * @param point The position of the node, whose derivatives are augmented
 */
void addNodalSolnDerivatives(const libMesh::DofMap & dof_map,
                             const Elem & elem,
                             unsigned int node_index,
                             unsigned int var_num,
                             unsigned int direction,
                             ADPoint & point);

/**
 * @param face A face of the displaced mesh: a lower-dimensional mortar element, or a surface
 * element without an interior parent
 * @param node_index The local index of the node in \p face
 * @param sys The system that holds the displacement variables
 * @param disp_numbers_and_directions The displacement variable numbers and their directions
 * @return The current coordinates of the node, with their derivatives with respect to the
 * displacement degrees of freedom, also when the node has none of its own
 */
ADPoint nodalCoordinate(
    const Elem & face,
    unsigned int node_index,
    const SystemBase & sys,
    const std::vector<std::pair<unsigned int, unsigned short>> & disp_numbers_and_directions);

/**
 * @param face A face of the displaced mesh, see the overload above
 * @param node_index The local index of the node in \p face
 * @param disp_vars The x, y, and z displacement variables; the z entry is null in 2D
 * @return The current coordinates of the node, with their derivatives with respect to the
 * displacement degrees of freedom, also when the node has none of its own
 */
ADPoint nodalCoordinate(const Elem & face,
                        unsigned int node_index,
                        const std::array<const MooseVariable *, 3> & disp_vars);

/**
 * @param disp_vars The x, y, and z displacement variables; the z entry is null in 2D
 * @param sys The nonlinear system assembled by the mortar object
 * @return Whether every displacement variable is nodal and belongs to \p sys, as nodal-normal
 * derivatives require
 */
bool supportsNodalNormalDerivatives(const std::array<const MooseVariable *, 3> & disp_vars,
                                    const SystemBase & sys);

/**
 * Error unless supportsNodalNormalDerivatives() holds
 * @param object The mortar object whose parameters name the displacement variables
 * @param disp_vars The x, y, and z displacement variables; the z entry is null in 2D
 * @param param_names The parameters of \p object that name each entry of \p disp_vars
 * @param sys The nonlinear system assembled by \p object
 */
void checkNodalNormalDisplacements(const MooseBase & object,
                                   const std::array<const MooseVariable *, 3> & disp_vars,
                                   const std::array<std::string, 3> & param_names,
                                   const SystemBase & sys);

/**
 * Cache of the secondary nodal normals and tangents of one mortar interface, carrying
 * their displacement derivatives while a Jacobian is assembled. Residual-only evaluations hold the
 * stored nodal geometry values. Call \p clear() whenever the displaced geometry changes.
 */
class ADNodalFrames
{
public:
  /**
   * @param disp_vars The x, y, and z displacement variables; the z entry is null in 2D
   */
  explicit ADNodalFrames(const std::array<const MooseVariable *, 3> & disp_vars)
    : _disp_vars(disp_vars)
  {
  }

  /**
   * @param amg The mortar generation object of the interface
   * @param node A secondary node
   * @param stored_normal The stored normal at \p node, used when \p do_derivatives is false
   * @param do_derivatives Whether to include displacement derivatives
   * @return The unit normal at \p node
   */
  const ADRealVectorValue & normal(const AutomaticMortarGeneration & amg,
                                   const Node & node,
                                   const Point & stored_normal,
                                   bool do_derivatives);

  /**
   * @return The nodal tangents (nodalTangents()) at \p node, built from \p normal() with the
   * same arguments. They carry displacement derivatives exactly when that normal does.
   */
  const std::array<ADRealVectorValue, 2> & tangents(const AutomaticMortarGeneration & amg,
                                                    const Node & node,
                                                    const Point & stored_normal,
                                                    bool do_derivatives);

  /**
   * Interpolate the nodal normals of \p secondary_elem to reference points in the same way as
   * AutomaticMortarGeneration::getNormals()
   * @param amg The mortar generation object of the interface
   * @param secondary_elem The lower-dimensional secondary element
   * @param xi_pts The reference points on \p secondary_elem
   * @param stored_normals The stored interpolated normals at \p xi_pts, which also fix the sign
   * convention of a periodic interface
   * @param do_derivatives Whether to include displacement derivatives
   * @return The interpolated normals, one per point
   */
  std::vector<ADRealVectorValue> interpolatedNormals(const AutomaticMortarGeneration & amg,
                                                     const Elem & secondary_elem,
                                                     const std::vector<Point> & xi_pts,
                                                     const std::vector<Point> & stored_normals,
                                                     bool do_derivatives);

  void clear();

private:
  const std::array<const MooseVariable *, 3> _disp_vars;
  std::unordered_map<const Node *, ADRealVectorValue> _normals;
  std::unordered_map<const Node *, std::array<ADRealVectorValue, 2>> _tangents;
};
}
}
