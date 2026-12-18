//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details

#pragma once

#include "PressureJumpModel.h"

#include <unordered_map>

/**
 * Computes the pressure gradient throughout a face for periodic BCs, via FaceInfo
 */
class PeriodicPressureJump : public PressureJumpModel
{
public:
  /// Return the input parameters for this pressure-jump model.
  static InputParameters validParams();

  /**
   * Construct the periodic pressure jump model.
   * @param params The input parameters for the model
   */
  PeriodicPressureJump(const InputParameters & params);

  /**
   * Compute pressure jump throughout the assigned FaceInfo (that has periodic boundary)
   * @param fi The internal face carrying the pressure jump
   * @param face_mass_flux The signed mass flux through the face
   */
  Real computePressureJump(const FaceInfo & fi, Real face_mass_flux) const override;

  ///
  const std::vector<Real> & getPressureHeads();

private:
  /// Pressure head lost from primary to secondary, one per pair
  const std::vector<Real> & _periodic_heads;

  /// Owner boundary ID -> (index into _periodic_heads, sign)
  std::unordered_map<BoundaryID, std::pair<unsigned int, Real>> _index_sign_by_owner_id;
};
