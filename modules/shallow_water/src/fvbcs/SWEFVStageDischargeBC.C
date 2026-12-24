//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SWEFVStageDischargeBC.h"

registerMooseObject("ShallowWaterApp", SWEFVStageDischargeBC);

InputParameters
SWEFVStageDischargeBC::validParams()
{
  InputParameters params = SWEFVFluxBCBase::validParams();
  params.addClassDescription(
      "Open boundary for subcritical shallow water flow that prescribes the free surface "
      "elevation, the normal discharge per unit width, or both. The boundary condition acts on "
      "the water depth variable and assembles the mass and all momentum equations.");
  params.addParam<MooseFunctorName>("stage",
                                    "Free surface elevation, water depth plus bed elevation");
  params.addParam<MooseFunctorName>(
      "discharge", "Discharge per unit width normal to the boundary, positive into the domain");
  return params;
}

SWEFVStageDischargeBC::SWEFVStageDischargeBC(const InputParameters & params)
  : SWEFVFluxBCBase(params),
    _stage(isParamValid("stage") ? &getFunctor<ADReal>("stage") : nullptr),
    _discharge(isParamValid("discharge") ? &getFunctor<ADReal>("discharge") : nullptr)
{
  if (!_stage && !_discharge)
    paramError("stage", "At least one of 'stage' and 'discharge' must be provided.");
}

SWE::State<ADReal>
SWEFVStageDischargeBC::ghostState(const SWE::State<ADReal> & interior,
                                  const ADReal & g,
                                  const RealVectorValue & normal,
                                  const Moose::FaceArg & face,
                                  const Moose::StateArg & time) const
{
  using std::max;
  using std::sqrt;

  // velocity of the boundary cell along the outward normal and its tangential part
  const auto velocity = SWE::velocity(interior, _dry_depth);
  const ADReal un = velocity * normal;
  const ADRealVectorValue tangential_velocity = velocity - un * normal;

  // the bed is extrapolated, so the hydrostatic reconstruction leaves both depths unchanged
  SWE::State<ADReal> ghost;
  ghost.b = interior.b;
  ghost.h = _stage ? max((*_stage)(face, time) - interior.b, ADReal(0)) : interior.h;

  // ghost momentum along the outward normal; the tangential velocity is extrapolated unless both
  // stage and discharge are prescribed
  ADReal hun;
  ADRealVectorValue ghost_tangential_velocity = tangential_velocity;
  if (_discharge)
  {
    hun = -(*_discharge)(face, time);
    if (_stage)
      ghost_tangential_velocity = ADRealVectorValue(0, 0, 0);
  }
  else
  {
    // Gravity wave celerity. A dry state has none, and the derivative of the square root is
    // unbounded at zero depth.
    const auto celerity = [&](const ADReal & h)
    { return MetaPhysicL::raw_value(h) > 0 ? ADReal(sqrt(g * h)) : ADReal(0); };

    // un + 2 c is invariant along the characteristic that travels from the boundary cell to the
    // boundary
    hun = ghost.h * (un + 2 * (celerity(interior.h) - celerity(ghost.h)));
  }

  ghost.q = hun * normal + ghost.h * ghost_tangential_velocity;
  return ghost;
}
