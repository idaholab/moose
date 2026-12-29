//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "MeshGenerator.h"

/**
 * Generates a tensor product B-spline (isogeometric) mesh on a line, rectangle, or box.
 *
 * The mesh has the same structure as an isogeometric mesh read from an ExodusII file with Bezier
 * extraction data: one NodeElem per spline control point, carrying the spline degrees of freedom,
 * and one rational Bezier element per knot span, whose nodes are constrained to the control
 * points through the Bezier extraction operator. Variables of the RATIONAL_BERNSTEIN family on
 * this mesh use the smooth spline basis, with continuity C^(p-1) across elements.
 */
class BSplineBoxMeshGenerator : public MeshGenerator
{
public:
  static InputParameters validParams();

  BSplineBoxMeshGenerator(const InputParameters & parameters);

  std::unique_ptr<MeshBase> generate() override;

private:
  /// Mesh dimension
  const unsigned int _dim;

  /// Spline degree in every direction
  const unsigned int _degree;

  /// Number of knot spans (elements) per direction
  std::vector<unsigned int> _n_elems;

  /// Lower box corner per direction
  std::vector<Real> _min;
  /// Upper box corner per direction
  std::vector<Real> _max;
};
