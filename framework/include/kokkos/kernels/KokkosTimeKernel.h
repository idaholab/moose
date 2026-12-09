//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosKernel.h"

namespace Moose::Kokkos
{

/**
 * The base class for Kokkos time-derivative kernels
 */
class TimeKernel : public Kernel
{
public:
  static InputParameters validParams();

  /**
   * Constructor
   */
  TimeKernel(const InputParameters & parameters);

  /**
   * Copy constructor for parallel dispatch
   */
  TimeKernel(const TimeKernel & object);

protected:
  /**
   * Time derivative of the current solution at quadrature points
   */
  const VariableValue _u_dot;
  /**
   * Derivative of u_dot with respect to u
   */
  Array<Real> _du_dot_du;
};

} // namespace Moose::Kokkos
