//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMGlobalScalarVariableUtils.h"
#include "InputParameters.h"
#include "MFEMContainers.h"
#include "MooseTypes.h"

namespace Moose::MFEM
{

void
CheckTestVariableIsNotTimeDerivative(const InputParameters & parameters,
                                     const TimeDerivativeMap & time_derivative_map)
{
  const auto & var_name = parameters.get<VariableName>("variable");
  if (time_derivative_map.isTimeDerivative(var_name))
    parameters.paramError(
        "variable",
        "'",
        var_name,
        "' is the time derivative of a global scalar variable, so has no equation of its own.");
}
}

#endif
