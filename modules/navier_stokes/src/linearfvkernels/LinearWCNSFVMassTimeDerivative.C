//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "LinearWCNSFVMassTimeDerivative.h"
#include "TimeIntegrator.h"
#include "NS.h"

registerMooseObject("NavierStokesApp", LinearWCNSFVMassTimeDerivative);

InputParameters
LinearWCNSFVMassTimeDerivative::validParams()
{
  InputParameters params = LinearFVElementalKernel::validParams();
  params.addClassDescription("Adds the mass storage term eps * d(rho)/dt of the weakly-compressible "
                             "continuity equation to the pressure correction equation.");
  params.addRequiredParam<MooseFunctorName>(
      NS::density,
      "The stored density. Its time derivative must come from the same time integrator and states "
      "as the momentum and energy storage terms for the scheme to conserve mass and energy.");
  params.addParam<MooseFunctorName>(
      "drho_dp",
      0,
      "The derivative of the density with respect to the pressure. It only affects the "
      "convergence of the outer iterations, not the converged solution, so it may be approximate. "
      "Zero gives an explicit density time derivative.");
  params.addParam<MooseFunctorName>(NS::porosity, 1, "The porosity");
  return params;
}

LinearWCNSFVMassTimeDerivative::LinearWCNSFVMassTimeDerivative(const InputParameters & params)
  : LinearFVElementalKernel(params),
    _rho(getFunctor<Real>(NS::density)),
    _drho_dp(getFunctor<Real>("drho_dp")),
    _eps(getFunctor<Real>(NS::porosity)),
    _time_integrator(_sys.getTimeIntegrator(_var_num))
{
}

Real
LinearWCNSFVMassTimeDerivative::pressureCoefficient() const
{
  const auto elem_arg = makeElemArg(_current_elem_info->elem());
  const auto state = determineState();
  return _time_integrator.timeDerivativeMatrixContribution(_eps(elem_arg, state) *
                                                           _drho_dp(elem_arg, state));
}

Real
LinearWCNSFVMassTimeDerivative::computeMatrixContribution()
{
  return pressureCoefficient() * _current_elem_volume;
}

Real
LinearWCNSFVMassTimeDerivative::computeRightHandSideContribution()
{
  // The pressure correction equation is assembled as sum_f mdot_f = 0 with the predicted fluxes
  // on the right hand side, where outflow is positive (see LinearFVDivergence). The storage term
  // eps V d(rho)/dt joins the outflow, so it enters the right hand side with a negative sign. The
  // pressure term of the linearization cancels its matrix contribution at convergence, p = p^k.
  const auto elem_arg = makeElemArg(_current_elem_info->elem());
  const auto state = determineState();
  const Real p_k = _var.getElemValue(*_current_elem_info, state);
  return (pressureCoefficient() * p_k - _eps(elem_arg, state) * _rho.dot(elem_arg, state)) *
         _current_elem_volume;
}
