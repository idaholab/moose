//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#pragma once

class InputParameters;

namespace Moose::MFEM
{
class TimeDerivativeMap;

/// Error if the global scalar variable named by parameter 'variable' of @p parameters is the time
/// derivative of another global scalar variable, and so has no equation of its own.
void CheckTestVariableIsNotTimeDerivative(const InputParameters & parameters,
                                          const TimeDerivativeMap & time_derivative_map);
}

#endif
