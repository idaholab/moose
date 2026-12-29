//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ImmersedFlowWallAction.h"
#include "FEProblemBase.h"

#include <iomanip>
#include <sstream>

#include "libmesh/int_range.h"

#include <algorithm>

registerMooseAction("ImmersedBoundaryMethodApp", ImmersedFlowWallAction, "add_dirac_kernel");
registerMooseAction("ImmersedBoundaryMethodApp", ImmersedFlowWallAction, "add_dg_kernel");

InputParameters
ImmersedFlowWallAction::validParams()
{
  InputParameters params = Action::validParams();
  params.addClassDescription("Adds the immersed wall terms of one incompressible flow surface: the "
                             "viscous Nitsche terms, the pressure traction and the pressure "
                             "adjoint term of each velocity component, and the ghost penalties.");
  params.addRequiredParam<std::vector<NonlinearVariableName>>(
      "velocity", "Velocity variables, one per active component in x, y, z order.");
  params.addRequiredParam<NonlinearVariableName>("pressure", "Incompressible pressure.");
  params.addRequiredParam<UserObjectName>(
      "surface_quadrature", "ImmersedSurfaceQuadrature providing points on the immersed surface.");
  params.addRangeCheckedParam<Real>(
      "viscosity",
      1.0,
      "viscosity > 0",
      "Dynamic viscosity. It scales the Nitsche penalty and the ghost penalties, so every term of "
      "the wall uses the same value.");
  params.addParam<std::vector<MooseFunctorName>>(
      "wall_velocity",
      std::vector<MooseFunctorName>{"0"},
      "Prescribed wall velocity, one entry per component or a single entry used for all.");
  MooseEnum formulation("symmetric nonsymmetric", "symmetric");
  params.addParam<MooseEnum>("formulation",
                             formulation,
                             "Sign of the adjoint terms. The viscous and pressure halves always "
                             "receive the same value.");
  // Above the stability threshold of 10 to 20, a larger penalty reduces the wall slip. On the 3D
  // Stokes sphere, 20 slipped 2 to 3 times more than 160 for the same velocity error, and on the
  // DFG 2D-1 cylinder 160 gave the same or smaller drag error.
  params.addRangeCheckedParam<Real>(
      "penalty",
      160.,
      "penalty >= 0",
      "Dimensionless Nitsche penalty beta of the viscous wall term beta mu / h. Larger than the "
      "ImmersedNitscheBC default for scalar problems, because a flow wall leaks less and gives a "
      "more accurate wall traction with it.");
  params.addRangeCheckedParam<Real>(
      "ghost_penalty",
      0.01,
      "ghost_penalty >= 0",
      "Dimensionless ghost penalty gamma_1 on the velocity components, the ghost_penalty of "
      "ImmersedDerivativeJump; 0 adds no velocity ghost penalty.");
  params.addRangeCheckedParam<Real>(
      "second_ghost_penalty",
      0.001,
      "second_ghost_penalty > 0",
      "Dimensionless coefficient gamma_2 of the second normal derivative jump of the velocity.");
  params.addRangeCheckedParam<Real>(
      "pressure_ghost_penalty",
      0.,
      "pressure_ghost_penalty >= 0",
      "Dimensionless ghost penalty on the pressure, used for both of its jump terms; 0 adds none.");
  params.addParam<SubdomainID>("cut_block_id",
                               "Block holding the cut cells, required by the ghost penalties.");
  params.addParam<std::vector<SubdomainName>>(
      "block", {}, "Blocks the wall terms act on; defaults to every block.");
  params.addRangeCheckedParam<Real>("density", 1., "density > 0", "Constant fluid density.");
  params.addRangeCheckedParam<Real>(
      "temporal_penalty",
      0.,
      "temporal_penalty >= 0",
      "Coefficient of the transient wall penalty on each momentum equation, which scales with "
      "the density times the cell size over the time step.");
  return params;
}

ImmersedFlowWallAction::ImmersedFlowWallAction(const InputParameters & params)
  : Action(params), _velocities(getParam<std::vector<NonlinearVariableName>>("velocity"))
{
  if (_velocities.empty() || _velocities.size() > 3)
    paramError("velocity", "Give one velocity variable for each component, in x, y, z order.");
  const auto & wall = getParam<std::vector<MooseFunctorName>>("wall_velocity");
  if (wall.size() != 1 && wall.size() != _velocities.size())
    paramError("wall_velocity",
               "Give one wall velocity for each of the ",
               _velocities.size(),
               " components, or a single entry used for all of them.");
  const auto ghost_penalty = getParam<Real>("ghost_penalty");
  const auto pressure_ghost_penalty = getParam<Real>("pressure_ghost_penalty");
  if ((ghost_penalty > 0 || pressure_ghost_penalty > 0) && !isParamValid("cut_block_id"))
    paramError("cut_block_id", "A ghost penalty needs the block holding the cut cells.");
}

std::string
ImmersedFlowWallAction::prefix() const
{
  std::string base = name();
  std::replace(base.begin(), base.end(), '/', '_');
  return base;
}

void
ImmersedFlowWallAction::act()
{
  static const std::array<std::string, 3> component{"x", "y", "z"};
  const auto surface = getParam<UserObjectName>("surface_quadrature");
  const auto viscosity = getParam<Real>("viscosity");
  // ImmersedNitscheBC takes its coefficient as a functor, which parses a number from its name;
  // write every digit so the functor and the ghost penalties use the same viscosity.
  std::ostringstream stream;
  stream << std::setprecision(std::numeric_limits<Real>::max_digits10) << viscosity;
  const MooseFunctorName viscosity_functor = stream.str();
  const auto & blocks = getParam<std::vector<SubdomainName>>("block");
  const auto & wall = getParam<std::vector<MooseFunctorName>>("wall_velocity");
  const auto & formulation = getParam<MooseEnum>("formulation");
  const auto pressure = getParam<NonlinearVariableName>("pressure");

  const auto set_blocks = [&blocks](InputParameters & params)
  {
    if (!blocks.empty())
      params.set<std::vector<SubdomainName>>("block") = blocks;
  };

  if (_current_task == "add_dirac_kernel")
    for (const auto i : index_range(_velocities))
    {
      const auto & wall_value = wall.size() == 1 ? wall[0] : wall[i];

      // The viscous consistency, adjoint and penalty terms of this component.
      auto viscous = _factory.getValidParams("ImmersedNitscheBC");
      viscous.set<NonlinearVariableName>("variable") = _velocities[i];
      viscous.set<UserObjectName>("surface_quadrature") = surface;
      viscous.set<MooseFunctorName>("value") = wall_value;
      viscous.set<MooseFunctorName>("coefficient") = viscosity_functor;
      viscous.set<MooseEnum>("formulation") = formulation;
      viscous.set<Real>("penalty") = getParam<Real>("penalty");
      set_blocks(viscous);
      _problem->addDiracKernel("ImmersedNitscheBC", prefix() + "_viscous_" + component[i], viscous);

      // The pressure half of the Nitsche adjoint term, in the mass equation.
      auto mass = _factory.getValidParams("ImmersedINSWall");
      mass.set<NonlinearVariableName>("variable") = pressure;
      mass.set<UserObjectName>("surface_quadrature") = surface;
      mass.set<MooseEnum>("row") = "mass";
      mass.set<MooseEnum>("component") = component[i];
      mass.set<std::vector<VariableName>>("velocity") = {_velocities[i]};
      mass.set<MooseFunctorName>("wall_value") = wall_value;
      mass.set<MooseEnum>("formulation") = formulation;
      set_blocks(mass);
      _problem->addDiracKernel("ImmersedINSWall", prefix() + "_mass_" + component[i], mass);

      // The pressure traction left by integrating the pressure gradient by parts.
      auto traction = _factory.getValidParams("ImmersedINSPressureTraction");
      traction.set<NonlinearVariableName>("variable") = _velocities[i];
      traction.set<UserObjectName>("surface_quadrature") = surface;
      traction.set<MooseEnum>("component") = component[i];
      traction.set<std::vector<VariableName>>("pressure") = {pressure};
      set_blocks(traction);
      _problem->addDiracKernel(
          "ImmersedINSPressureTraction", prefix() + "_traction_" + component[i], traction);

      // The transient wall penalty, when the viscous penalty is weak against the inertia.
      if (getParam<Real>("temporal_penalty") > 0)
      {
        auto inertia = _factory.getValidParams("ImmersedINSWall");
        inertia.set<NonlinearVariableName>("variable") = _velocities[i];
        inertia.set<UserObjectName>("surface_quadrature") = surface;
        inertia.set<MooseEnum>("row") = "momentum";
        inertia.set<MooseEnum>("component") = component[i];
        inertia.set<std::vector<VariableName>>("velocity") = {_velocities[i]};
        inertia.set<MooseFunctorName>("wall_value") = wall_value;
        inertia.set<Real>("density") = getParam<Real>("density");
        inertia.set<Real>("temporal_penalty") = getParam<Real>("temporal_penalty");
        set_blocks(inertia);
        _problem->addDiracKernel("ImmersedINSWall", prefix() + "_inertia_" + component[i], inertia);
      }
    }

  const auto ghost_penalty = getParam<Real>("ghost_penalty");
  const auto pressure_ghost_penalty = getParam<Real>("pressure_ghost_penalty");
  if (_current_task == "add_dg_kernel" && (ghost_penalty > 0 || pressure_ghost_penalty > 0))
  {
    const auto cut_block = getParam<SubdomainID>("cut_block_id");
    // first and second are the dimensionless coefficients of the two jump terms
    const auto ghost = [&](const std::string & suffix,
                           const NonlinearVariableName & variable,
                           Real first,
                           Real second,
                           bool pressure_scaling)
    {
      auto params = _factory.getValidParams("ImmersedDerivativeJump");
      params.set<NonlinearVariableName>("variable") = variable;
      params.set<Real>("ghost_penalty") = first;
      params.set<Real>("second_ghost_penalty") = second;
      params.set<Real>("coefficient") = viscosity;
      params.set<MooseEnum>("scaling") = pressure_scaling ? "pressure" : "velocity";
      params.set<SubdomainID>("cut_block_id") = cut_block;
      set_blocks(params);
      _problem->addDGKernel("ImmersedDerivativeJump", prefix() + "_ghost_" + suffix, params);
    };
    if (ghost_penalty > 0)
      for (const auto i : index_range(_velocities))
        ghost(component[i],
              _velocities[i],
              ghost_penalty,
              getParam<Real>("second_ghost_penalty"),
              false);
    if (pressure_ghost_penalty > 0)
      ghost("p", pressure, pressure_ghost_penalty, pressure_ghost_penalty, true);
  }
}
