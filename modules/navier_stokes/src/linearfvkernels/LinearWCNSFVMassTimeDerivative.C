//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "LinearWCNSFVMassTimeDerivative.h"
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
  params.addParam<MooseFunctorName>(NS::porosity, 1, "The porosity");
  return params;
}

LinearWCNSFVMassTimeDerivative::LinearWCNSFVMassTimeDerivative(const InputParameters & params)
  : LinearFVElementalKernel(params),
    _rho(getFunctor<Real>(NS::density)),
    _eps(getFunctor<Real>(NS::porosity))
{
}

Real
LinearWCNSFVMassTimeDerivative::computeMatrixContribution()
{
  return 0.0;
}

Real
LinearWCNSFVMassTimeDerivative::computeRightHandSideContribution()
{
  // The pressure correction equation is assembled as sum_f mdot_f = 0 with the predicted fluxes
  // on the right hand side, where outflow is positive (see LinearFVDivergence). The storage term
  // eps V d(rho)/dt joins the outflow, so it enters the right hand side with a negative sign.
  const auto elem_arg = makeElemArg(_current_elem_info->elem());
  const auto state = determineState();
  return -_eps(elem_arg, state) * _rho.dot(elem_arg, state) * _current_elem_volume;
}
