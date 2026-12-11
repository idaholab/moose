//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "IntegratedBC.h"
#include "GapConductance.h"

#include "libmesh/dense_matrix.h"
#include "libmesh/dense_vector.h"

class PenetrationInfo;

/**
 * Generic gap heat transfer model, with h_gap =  h_conduction + h_contact + h_radiation
 */
class GapHeatTransfer : public IntegratedBC
{
public:
  static InputParameters validParams();

  GapHeatTransfer(const InputParameters & parameters);

  virtual void initialSetup() override;
  void computeJacobian() override;

  void computeOffDiagJacobian(unsigned int jvar) override;

protected:
  virtual Real computeQpResidual() override;
  virtual Real computeQpJacobian() override;

  /**
   * compute the Jacobian contributions from the secondary side degrees of freedom
   */
  Real computeSecondaryQpJacobian();

  /**
   * compute the displacement Jacobian contributions from the secondary side degrees of freedom
   */
  Real computeSecondaryQpOffDiagJacobian(unsigned int jvar);

  /**
   * Compute the quadrature point data shared by all displacement Jacobian entries: the derivative
   * direction of the signed gap distance and, on the interior of the paired face, the factored
   * closest-point projection Jacobian and the reference gradient of the paired temperature
   */
  void computeProjectionDerivativeData();

  /// Derivative of the paired temperature caused by motion of either surface
  Real gapTemperatureDisplacementDerivative(unsigned int component,
                                            Real phi,
                                            const Point & dphi_reference,
                                            bool displacing_secondary);

  /// Derivative of the gap flux with respect to the paired-surface temperature
  Real gapTemperatureFluxDerivative() const;

  /// Relative derivative of the quadrature-point coordinate and surface measure factors
  Real integrationMeasureDerivative(unsigned int component,
                                    Real phi,
                                    const RealGradient & grad_phi) const;

  virtual Real computeQpOffDiagJacobian(unsigned jvar) override;

  virtual Real gapLength() const;
  virtual Real dgapLength(Real normalComponent) const;
  virtual Real computeSecondaryFluxContribution(Real grad_t);
  virtual void computeGapValues();

  GapConductance::GAP_GEOMETRY & _gap_geometry_type;

  const bool _quadrature;

  NumericVector<Number> * _secondary_flux;

  const MaterialProperty<Real> & _gap_conductance;
  const MaterialProperty<Real> & _gap_conductance_dT;
  /// Derivative of the gap conductance with respect to the paired temperature
  const OptionalMaterialProperty<Real> & _gap_conductance_dTgap;
  /// Derivative of the gap conductance with respect to the signed gap distance
  const OptionalMaterialProperty<Real> & _gap_conductance_ddistance;
  /// Derivative of the gap conductance with respect to the quadrature point position
  const OptionalMaterialProperty<RealGradient> & _gap_conductance_dpoint;
  /// Derivative of the gap conductance with respect to the gap conductivity function argument
  const OptionalMaterialProperty<Real> & _gap_conductance_dfunction_variable;
  /// Variable number of the gap conductivity function argument, if it is coupled
  const unsigned int _gap_conductivity_function_variable_number;

  const Real _min_gap;
  const unsigned int _min_gap_order;
  const Real _max_gap;

  Real _gap_temp;
  Real _gap_distance;
  Real _radius;
  Real _r1;
  Real _r2;

  /**
   * This is a factor that is used to gradually taper down the conductance if the
   * contact point is off the face and tangential_tolerance is nonzero.
   */
  Real _edge_multiplier;

  bool _has_info;

  std::vector<unsigned int> _disp_vars;

  /// Shape functions for the variable in the current off-diagonal block
  const VariablePhiValue * _jvar_phi;

  /// Gradients of the shape functions for the variable in the current off-diagonal block
  const VariablePhiGradient * _jvar_grad_phi;

  const VariableValue & _gap_distance_value;
  const VariableValue & _gap_temp_value;

  PenetrationLocator * _penetration_locator;
  const bool _warnings;

  Point & _p1;
  Point & _p2;

  /// The current \p PenetratationInfo
  const PenetrationInfo * _pinfo;

  /// The phi values on the secondary side
  const std::vector<std::vector<Real>> * _secondary_side_phi;

  /// The secondary side element (this really is a *side* element, e.g. it has
  /// dimension: mesh_dimension - 1)
  const Elem * _secondary_side;

  /// The secondary side shape index
  unsigned int _secondary_j;

  /// Derivative of the signed gap distance with respect to the quadrature point position
  Point _distance_direction;

  /// Whether the paired temperature depends on the closest-point reference coordinates
  bool _has_projection_derivative;

  /// Factored Jacobian of the closest-point projection with respect to the reference coordinates
  DenseMatrix<Real> _projection_jacobian;

  /// Tangent vectors of the paired face at the closest point
  std::vector<RealGradient> _projection_tangents;

  /// Gradient of the paired temperature with respect to the reference coordinates
  RealGradient _reference_temperature_gradient;

  /// Work vectors for the closest-point projection derivative
  DenseVector<Real> _projection_rhs;
  DenseVector<Real> _projection_solution;
};
