//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "XFEMInterface.h"

/**
 * Quadrature modification with closed-form measures, for testing the assembly hooks shared with
 * XFEM without a module.
 *
 * The standard volume and face points with x greater than the interface position receive a
 * constant multiplier.
 */
class TestElementQuadrature : public XFEMInterface
{
public:
  static InputParameters validParams();

  TestElementQuadrature(const InputParameters & params);

  /// The mesh is never modified
  virtual bool update(Real /*time*/,
                      const std::vector<std::shared_ptr<NonlinearSystemBase>> & /*nl*/,
                      AuxiliarySystem & /*aux*/) override;

  /// No nodes are created
  virtual void initSolution(const std::vector<std::shared_ptr<NonlinearSystemBase>> & /*nl*/,
                            AuxiliarySystem & /*aux*/) override;

  /// No element is cut or healed
  bool updateHeal() override { return false; }

  virtual bool getXFEMWeights(MooseArray<Real> & weights,
                              const Elem * elem,
                              libMesh::QBase * qrule,
                              const MooseArray<Point> & q_points) override;

  virtual bool getXFEMFaceWeights(MooseArray<Real> & weights,
                                  const Elem * elem,
                                  libMesh::QBase * qrule,
                                  const MooseArray<Point> & q_points,
                                  unsigned int side) override;

private:
  /// Fill the multipliers of the standard points
  bool multipliers(MooseArray<Real> & weights, const MooseArray<Point> & q_points) const;

  /// Multiplier of the standard points beyond the interface
  const Real _factor;

  /// Position of the interface along x
  const Real _interface;
};

inline bool
TestElementQuadrature::update(Real /*time*/,
                              const std::vector<std::shared_ptr<NonlinearSystemBase>> & /*nl*/,
                              AuxiliarySystem & /*aux*/)
{
  return false;
}

inline void
TestElementQuadrature::initSolution(
    const std::vector<std::shared_ptr<NonlinearSystemBase>> & /*nl*/, AuxiliarySystem & /*aux*/)
{
}
