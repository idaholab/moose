//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SWECFLTimeStepSize.h"
#include "SWEFluxUtils.h"

#include <algorithm>
#include <limits>

registerMooseObject("ShallowWaterApp", SWECFLTimeStepSize);

InputParameters
SWECFLTimeStepSize::validParams()
{
  InputParameters params = ElementPostprocessor::validParams();
  params.addClassDescription("Computes the largest time step that satisfies the CFL condition of "
                             "the shallow water equations in every cell that holds water.");
  params.addRequiredParam<MooseFunctorName>("h", "Water depth");
  params.addRequiredParam<MooseFunctorName>("hu", "x-momentum per unit area, h*u");
  params.addRequiredParam<MooseFunctorName>("hv", "y-momentum per unit area, h*v");
  params.addParam<MooseFunctorName>(
      "hw", "z-momentum per unit area, h*w, on a surface mesh embedded in three dimensions");
  // standard acceleration of gravity in m/s^2
  params.addParam<MooseFunctorName>("gravity", "9.81", "Gravitational acceleration");
  // Second-order strong stability preserving Runge-Kutta time integration with a limited linear
  // reconstruction is stable up to a Courant number of 1 in one dimension; 0.5 keeps a margin for
  // the linear reconstruction and for waves that enter a cell through several faces at once.
  params.addRangeCheckedParam<Real>(
      "cfl", 0.5, "cfl>0 & cfl<=1", "Courant number of the time step");
  // a depth of one micrometer in SI units, far below any resolved flow depth
  params.addRangeCheckedParam<Real>(
      "dry_depth",
      1e-6,
      "dry_depth>0",
      "Water depth below which the velocity is reduced continuously to zero instead of being the "
      "ratio of momentum and depth");

  // PostprocessorDT needs the value before the first step and after every step
  params.set<ExecFlagEnum>("execute_on") = {EXEC_INITIAL, EXEC_TIMESTEP_END};
  params.suppressParameter<ExecFlagEnum>("execute_on");

  return params;
}

SWECFLTimeStepSize::SWECFLTimeStepSize(const InputParameters & parameters)
  : ElementPostprocessor(parameters),
    _cfl(getParam<Real>("cfl")),
    _h(getFunctor<Real>("h")),
    _hu(getFunctor<Real>("hu")),
    _hv(getFunctor<Real>("hv")),
    _hw(isParamValid("hw") ? &getFunctor<Real>("hw") : nullptr),
    _g(getFunctor<Real>("gravity")),
    _dry_depth(getParam<Real>("dry_depth")),
    _dt(std::numeric_limits<Real>::max())
{
}

void
SWECFLTimeStepSize::initialize()
{
  _dt = std::numeric_limits<Real>::max();
}

void
SWECFLTimeStepSize::execute()
{
  const auto elem_arg = makeElemArg(_current_elem);
  const auto time = determineState();

  // the bed elevation does not enter the wave speeds
  const SWE::State<Real> state = {
      _h(elem_arg, time),
      {_hu(elem_arg, time), _hv(elem_arg, time), _hw ? (*_hw)(elem_arg, time) : 0},
      0};
  // The flux treats only cells without water as dry, so every cell with water limits the step.
  if (state.h <= 0)
    return;

  const Real wave_speed =
      SWE::velocity(state, _dry_depth).norm() + std::sqrt(_g(elem_arg, time) * state.h);

  // Length that the waves through the faces need to cross to empty the cell: twice the volume
  // over the surface of the cell. This is the cell size in one dimension, half the edge of a
  // square and the radius of the inscribed circle of a triangle. The end points of a
  // one-dimensional cell count as faces of unit area.
  Real surface = 0;
  if (_current_elem->dim() == 1)
    surface = 2;
  else
    for (const auto s : _current_elem->side_index_range())
      surface += _current_elem->build_side_ptr(s)->volume();
  const Real length = 2 * _current_elem->volume() / surface;

  _dt = std::min(_dt, _cfl * length / wave_speed);
}

void
SWECFLTimeStepSize::threadJoin(const UserObject & y)
{
  const auto & pps = cast_ref<const SWECFLTimeStepSize &>(y);
  _dt = std::min(_dt, pps._dt);
}

void
SWECFLTimeStepSize::finalize()
{
  gatherMin(_dt);
}

Real
SWECFLTimeStepSize::getValue() const
{
  return _dt;
}
