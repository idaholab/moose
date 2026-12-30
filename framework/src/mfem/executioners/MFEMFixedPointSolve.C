//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMFixedPointSolve.h"

MFEMFixedPointSolve::MFEMFixedPointSolve(Executioner & ex) : FixedPointSolve(ex)
{
  // Only plain Picard iteration is implemented for MFEM problems, so reject the settings of the
  // other algorithms and of variable or postprocessor transformation (relaxation) rather than
  // ignore them. A relaxation factor other than 1 already requires transformed quantities.
  if (getParam<MooseEnum>("fixed_point_algorithm") != "picard")
    paramError("fixed_point_algorithm",
               "Only Picard fixed point iteration is supported for MFEM problems.");
  if (!_transformed_vars.empty())
    paramError("transformed_variables",
               "Transforming variables in fixed point iterations is not supported for MFEM "
               "problems.");
  if (!_transformed_pps.empty())
    paramError("transformed_postprocessors",
               "Transforming postprocessors in fixed point iterations is not supported for MFEM "
               "problems.");
  if (!_secondary_transformed_variables.empty() || !_secondary_transformed_pps.empty())
    mooseError("Transforming variables or postprocessors in fixed point iterations is not "
               "supported for MFEM sub-applications. Remove 'transformed_variables' and "
               "'transformed_postprocessors' from the parent application's MultiApp.");
}

void
MFEMFixedPointSolve::copyPreviousFixedPointSolutionForSystem(SystemBase * /*sys*/)
{
  mooseError("Keeping the previous MultiApp fixed point iteration solution of a system is not "
             "supported for MFEM problems.");
}

#endif
