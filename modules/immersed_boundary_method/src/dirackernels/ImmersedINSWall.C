//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ImmersedINSWall.h"
#include "ImmersedIGA.h"
#include "ImmersedNitscheBC.h"
#include "NonlinearSystemBase.h"
#include "ImmersedINSPressureTraction.h"
#include "KernelBase.h"

#include "libmesh/elem.h"

registerMooseObject("ImmersedBoundaryMethodApp", ImmersedINSWall);

InputParameters
ImmersedINSWall::validParams()
{
  auto params = ImmersedSurfaceKernelBase::validParams();
  params.addClassDescription("Immersed wall terms for incompressible flow: the pressure adjoint "
                             "term in the mass equation (row = mass) or the transient wall "
                             "penalty in a momentum equation (row = momentum). Usually created "
                             "by the ImmersedFlowWall block.");
  params.addRequiredParam<MooseEnum>("row", MooseEnum("mass momentum"), "Equation row.");
  params.addRequiredParam<MooseEnum>("component", MooseEnum("x=0 y=1 z=2"), "Velocity component.");
  params.addRequiredCoupledVar("velocity", "Velocity variable for this component.");
  params.addParam<MooseFunctorName>("wall_value",
                                    0.,
                                    "Prescribed Cartesian component of wall velocity, evaluated at "
                                    "the surface quadrature point.");
  MooseEnum formulation("symmetric nonsymmetric", "symmetric");
  params.addParam<MooseEnum>(
      "formulation",
      formulation,
      "Sign of the adjoint pressure velocity wall term. Use the same value as the "
      "ImmersedNitscheBC objects on this surface.");
  params.addRangeCheckedParam<Real>("density", 1., "density > 0", "Constant fluid density.");
  params.addRangeCheckedParam<Real>(
      "temporal_penalty",
      0.,
      "temporal_penalty >= 0",
      "Coefficient of the transient wall penalty, which scales with the "
      "density times the cell size over the time step.");
  params.addRangeCheckedParam<Real>(
      "outside_factor",
      "outside_factor >= 0 & outside_factor < 1",
      "Fictitious weight. Defaults to the active ImmersedIGA value or zero without a mask.");
  return params;
}

ImmersedINSWall::ImmersedINSWall(const InputParameters & parameters)
  : ImmersedSurfaceKernelBase(parameters),
    _mass_row(getParam<MooseEnum>("row") == "mass"),
    _component(getParam<MooseEnum>("component")),
    _velocity(adCoupledValue("velocity")),
    _wall_value(getFunctor<ADReal>("wall_value")),
    _density(getParam<Real>("density")),
    _temporal_penalty(getParam<Real>("temporal_penalty")),
    _adjoint_sign(getParam<MooseEnum>("formulation") == "symmetric" ? 1.0 : -1.0)
{
  if (!_mass_row && coupled("velocity") != _var.number())
    paramError("velocity", "The momentum penalty must act on its own velocity equation.");
  if (_mass_row && isParamSetByUser("temporal_penalty"))
    paramError("temporal_penalty", "The time step penalty acts on a momentum equation.");
  if (!_mass_row && !_is_transient && _temporal_penalty > 0)
    paramError("temporal_penalty", "The inertial penalty requires a transient problem.");
}

void
ImmersedINSWall::initialSetup()
{
  ImmersedSurfaceKernelBase::initialSetup();
  if (_mass_row)
  {
    _flux_jump = interfaceContrast();
    checkFormulation();
    checkWallPartners();
  }
}

void
ImmersedINSWall::checkFormulation() const
{
  // The viscous adjoint term of ImmersedNitscheBC and the pressure adjoint term here are the
  // two halves of one Nitsche adjoint term, so they must have the same sign.
  auto * nl = dynamic_cast<NonlinearSystemBase *>(&_var.sys());
  if (!nl)
    return;
  const auto & surface = getParam<UserObjectName>("surface_quadrature");
  const std::string velocity = coupledName("velocity");
  const bool symmetric = _adjoint_sign > 0;
  for (const auto & object : nl->getDiracKernelWarehouse().getObjects(_tid))
  {
    const auto * wall = dynamic_cast<const ImmersedNitscheBC *>(object.get());
    if (!wall || wall->getParam<UserObjectName>("surface_quadrature") != surface)
      continue;
    const std::string wall_variable = wall->getParam<NonlinearVariableName>("variable");
    const bool wall_symmetric = wall->getParam<MooseEnum>("formulation") == "symmetric";
    if (wall_variable == velocity && wall_symmetric != symmetric)
      paramError("formulation",
                 "ImmersedNitscheBC '",
                 wall->name(),
                 "' imposes the wall condition on '",
                 velocity,
                 "' with a different formulation. The viscous and pressure adjoint terms "
                 "must have the same sign: set the same 'formulation' on both objects.");
  }
}

ADReal
ImmersedINSWall::computeQpResidual()
{
  if (_i == 0)
  {
    const Moose::ElemPointArg arg{_current_elem, _current_point, false};
    const ADReal slip = _velocity[_qp] - _wall_value(arg, determineState());
    const auto & rule = surfaceRule();
    if (_mass_row)
      // -int alpha q div(u) + s (1-eps) int q (u-g).n_f, s = +1 symmetric, -1 nonsymmetric
      _residual_factor = _adjoint_sign * _flux_jump * slip * rule.weighted_normal(_component);
    else
    {
      Real transient_scale = 0.;
      if (_temporal_penalty > 0)
      {
        if (_dt <= 0)
          mooseError("ImmersedINSWall requires a positive time step.");
        transient_scale = _temporal_penalty * _density * _current_elem->hmax() / _dt;
      }
      _residual_factor = rule.weight * transient_scale * slip;
    }
  }
  return _residual_factor * _test[_i][_qp];
}

void
ImmersedINSWall::checkWallPartners() const
{
  // The wall terms are written for the Laplace form momentum operator with the pressure gradient
  // integrated by parts, and need exactly one pressure traction per velocity component.
  auto * nl = dynamic_cast<NonlinearSystemBase *>(&_var.sys());
  if (!nl)
    return;
  const std::string velocity = coupledName("velocity");
  for (const auto & kernel : nl->getKernelWarehouse().getObjects(_tid))
  {
    if (!kernel->isParamValid("variable") ||
        std::string(kernel->getParam<NonlinearVariableName>("variable")) != velocity)
      continue;
    if (kernel->type() == "INSMomentumTractionForm")
      paramError(
          "velocity",
          "Kernel '",
          kernel->name(),
          "' uses the traction form; the immersed wall terms require INSMomentumLaplaceForm.");
    if (kernel->isParamValid("integrate_p_by_parts") &&
        !kernel->getParam<bool>("integrate_p_by_parts"))
      paramError("velocity",
                 "Kernel '",
                 kernel->name(),
                 "' does not integrate the pressure gradient by parts; the immersed wall terms "
                 "require integrate_p_by_parts = true.");
  }
  const auto & surface = getParam<UserObjectName>("surface_quadrature");
  unsigned int tractions = 0;
  for (const auto & object : nl->getDiracKernelWarehouse().getObjects(_tid))
  {
    const auto * traction = dynamic_cast<const ImmersedINSPressureTraction *>(object.get());
    if (!traction || traction->getParam<UserObjectName>("surface_quadrature") != surface ||
        std::string(traction->getParam<NonlinearVariableName>("variable")) != velocity)
      continue;
    ++tractions;
    if (static_cast<unsigned int>(traction->getParam<MooseEnum>("component")) != _component)
      paramError("component",
                 "ImmersedINSPressureTraction '",
                 traction->name(),
                 "' acts on '",
                 velocity,
                 "' with a different component.");
  }
  if (tractions != 1)
    paramError("velocity",
               "Expected one ImmersedINSPressureTraction on '",
               velocity,
               "' and this surface, found ",
               tractions,
               ".");
}
