//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "KokkosSingleVariableDiffusion.h"

registerKokkosResidualObject("MooseTestApp", KokkosSingleVariableDiffusion);

InputParameters
KokkosSingleVariableDiffusion::validParams()
{
  InputParameters params = KokkosDiffusion::validParams();
  params.addClassDescription(
      "KokkosDiffusion that rejects multiple variables and array variables.");
  params.set<bool>("_allow_multi_variable") = false;
  return params;
}

KokkosSingleVariableDiffusion::KokkosSingleVariableDiffusion(const InputParameters & parameters)
  : KokkosDiffusion(parameters)
{
}
