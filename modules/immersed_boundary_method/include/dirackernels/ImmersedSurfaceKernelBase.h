//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ADDiracKernel.h"
#include "ImmersedSurfaceQuadrature.h"

#include <unordered_map>
#include <vector>

/**
 * Integrates over immersed facets using MOOSE's shared set of Dirac evaluation points.
 */
class ImmersedSurfaceKernelBase : public ADDiracKernel
{
public:
  static InputParameters validParams();
  ImmersedSurfaceKernelBase(const InputParameters & parameters);
  void addPoints() override;

protected:
  /// Surface quadrature contributions merged at one shared Dirac point
  struct SurfaceRule
  {
    /// Sum of the surface weights
    Real weight = 0;
    /// Sum of the surface weights times the unit normals
    RealVectorValue weighted_normal;
    /// Upwinding needs each facet normal even when MOOSE merges nearby points.
    std::vector<const ImmersedSurfaceQuadrature::SurfacePoint *> samples;
  };

  /// Use the active volume mask and reject a conflicting explicit wall weight.
  Real interfaceContrast() const;

  /// Quadrature contributions belonging to the current shared Dirac point
  const SurfaceRule & surfaceRule() const;

private:
  /// Surface quadrature this kernel integrates with
  const ImmersedSurfaceQuadrature & _surface;
  /// Merged surface rules of each element, indexed by the shared Dirac point
  std::unordered_map<const Elem *, std::vector<SurfaceRule>> _rules;
};
