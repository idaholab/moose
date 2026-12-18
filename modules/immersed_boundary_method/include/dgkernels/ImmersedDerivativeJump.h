//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ADDGKernel.h"

#include "libmesh/fe_base.h"

#include <map>

class ImmersedIGA;

/**
 * Ghost penalty on the faces of cut cells, for a scalar, a velocity component or the pressure.
 * Penalizing derivative jumps across full interior faces ties the small physical part of a cut
 * cell to its neighbours, which keeps the system well conditioned whatever the cut.
 */
class ImmersedDerivativeJump : public ADDGKernel
{
public:
  static InputParameters validParams();
  ImmersedDerivativeJump(const InputParameters & parameters);
  void initialSetup() override;

protected:
  void precalculateResidual() override;
  ADReal computeQpResidual(Moose::DGResidualType type) override;

  /// Coefficient of the first normal derivative jump term, including the operator coefficient
  const Real _ghost_penalty;
  /// Coefficient of the second normal derivative jump term, including the operator coefficient
  const Real _second_ghost_penalty;
  /// Whether the penalty acts on the pressure of the incompressible Navier-Stokes equations
  const bool _pressure;
  /// Coefficient of the stabilized operator: k of -div(k grad u), or the viscosity
  const Real _coefficient;
  /// If supplied, couple faces incident on this cut block, from either side.
  const SubdomainID _cut_id;
  /// Coefficients of the solution on the element and the neighbor
  const MooseVariable::ADDofValues & _dof_values;
  const MooseVariable::ADDofValues & _neighbor_dof_values;
  /// Evaluates the second derivatives of the shape functions at the face points
  std::unique_ptr<libMesh::FEBase> _fe;
  /// Finite cell weighting, whose indicator is divided out of the masked face weights
  const ImmersedIGA * _weighting = nullptr;

  /// Face length scale: the smaller edge length of the two elements
  Real _h;
  /// Coefficient of the normal derivative of the test function at the current point
  ADReal _first;
  /// Coefficient of the second normal derivative of the test function at the current point
  ADReal _second;

private:
  /// Second normal derivatives of the shape functions at the points of one face, as [shape][qp]
  struct FaceShapes
  {
    std::vector<Point> points;
    std::vector<std::vector<Real>> element;
    std::vector<std::vector<Real>> neighbor;
  };

  /// Second normal derivatives of the shape functions of elem at the current face points
  void secondNormalDerivatives(const Elem & elem, std::vector<std::vector<Real>> & d_nn);

  /// Shape derivatives of every stabilized face, keyed by element id and side
  std::map<std::pair<dof_id_type, unsigned int>, FaceShapes> _shapes;
  /// Entry of the current face, or null if the face is not stabilized
  const FaceShapes * _face = nullptr;
};
