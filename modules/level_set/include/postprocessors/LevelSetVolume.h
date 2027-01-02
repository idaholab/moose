//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

// MOOSE includes
#include "ElementVariablePostprocessor.h"

// libMesh includes
#include "libmesh/fe_base.h"
#include "libmesh/fe_type.h"
#include "libmesh/enum_elem_type.h"
#include "libmesh/point.h"

#include <map>
#include <memory>
#include <vector>

/**
 * Postprocessor to compute the area/volume inside and outside of a level set contour.
 *
 * Each element is split into simplices, which are cut exactly along the linear interpolant.
 */
class LevelSetVolume : public ElementVariablePostprocessor
{
public:
  static InputParameters validParams();

  LevelSetVolume(const InputParameters & parameters);

  virtual void initialize() override;
  virtual void finalize() override;
  virtual void execute() override;
  virtual Real getValue() const override;
  virtual void threadJoin(const UserObject & y) override;
  virtual void computeQpValue() override {};

protected:
  /**
   * A division of the reference element into simplices
   */
  struct Division
  {
    /// The vertices of the simplices, in reference coordinates
    std::vector<Point> points;

    /// The simplices, each the dim + 1 indices into points of its vertices
    std::vector<std::vector<unsigned int>> simplices;
  };

  /// Whether \p elem is cut into simplices: an edge, triangle, quad, tet or hex
  static bool isCut(const Elem & elem);

  /// The division of the reference element of the type of \p elem, built on first use
  const Division & division(const Elem & elem);

  /**
   * @return The measure (length, area or volume) of the simplex with the given vertices, weighted
   * by the coordinate system factor
   */
  Real measure(const std::vector<Point> & vertices) const;

  /**
   * @return The measure of the part of the simplex with the given vertices on which the linearly
   * interpolated values are positive
   */
  Real outsideMeasure(const std::vector<Point> & vertices, const std::vector<Real> & values) const;

  /// The accumulated volume to return as a PostprocessorValue
  Real _volume;

  /// The level set contour to consider for computing inside vs. outside of the volume
  const Real & _threshold;

  /// Flag for triggering the internal volume calculation
  const bool _inside;

  /// The number of divisions of each element edge, the order of the variable unless given
  const unsigned int _subdivisions;

  /// The local degree of freedom values of the variable, in the order of its shape functions
  const VariableValue & _dof_values;

  /// The finite element type of the variable
  const libMesh::FEType _fe_type;

  /// The finite element of the variable for each element dimension, to evaluate the shape functions
  std::map<unsigned int, std::unique_ptr<libMesh::FEBase>> _fe;

  /// The division of the reference element for each element type
  std::map<libMesh::ElemType, Division> _divisions;

  /// The variable relative to the threshold at each point of the division of the current element
  std::vector<Real> _values;

  /// The positions of the vertices of the simplex being cut
  std::vector<Point> _simplex_vertices;

  /// The variable relative to the threshold at the vertices of the simplex being cut
  std::vector<Real> _simplex_values;
};
