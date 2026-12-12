//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMGlobalScalarKernel.h"
#include "MFEMProblem.h"
#include "MFEMGlobalScalarVariableUtils.h"

InputParameters
MFEMGlobalScalarKernel::validParams()
{
  InputParameters params = MFEMObject::validParams();
  params.registerBase("ScalarKernel");
  params.registerSystemAttributeName("ScalarKernel");
  params.addRequiredParam<VariableName>(
      "variable", "Global scalar variable labelling the equation this kernel contributes to");
  return params;
}

MFEMGlobalScalarKernel::MFEMGlobalScalarKernel(const InputParameters & parameters)
  : MFEMObject(parameters), _test_var_name(getParam<VariableName>("variable"))
{
  const auto & problem_data = getMFEMProblem().getProblemData();
  if (!problem_data.global_scalar_variables.Has(_test_var_name))
    paramError("variable", "'", _test_var_name, "' is not an MFEM global scalar variable.");
  Moose::MFEM::CheckTestVariableIsNotTimeDerivative(parameters, problem_data.time_derivative_map);
}

mfem::Coefficient &
MFEMGlobalScalarKernel::getMeshIndependentCoefficient(const std::string & param_name)
{
  // Other types, such as those of field variables and block-restricted properties, read data from
  // the mesh element they are evaluated in, which coefficientValue() does not provide. The
  // coefficient of an MFEMParsedFunction may depend on any of these, so is not accepted either.
  auto & coefficient = getScalarCoefficient(param_name);
  if (!dynamic_cast<mfem::ConstantCoefficient *>(&coefficient) &&
      !dynamic_cast<mfem::FunctionCoefficient *>(&coefficient))
    paramError(param_name,
               "'",
               getParam<MFEMScalarCoefficientName>(param_name),
               "' must be a number, function or postprocessor, or a material property defined by "
               "one of these without block restriction, as other coefficients are evaluated in a "
               "mesh element, which global scalar variables do not have. Use a ParsedFunction in "
               "place of an MFEMParsedFunction.");
  return coefficient;
}

mfem::real_t
MFEMGlobalScalarKernel::coefficientValue(mfem::Coefficient & coefficient)
{
  // Coefficients are evaluated at a point of an element, so use the 3D reference element, which
  // provides all three coordinates whatever the dimension of the mesh, with the identity map
  mfem::IsoparametricTransformation transformation;
  transformation.SetIdentityTransformation(mfem::Geometry::CUBE);
  mfem::IntegrationPoint origin;
  origin.Init(0);
  transformation.SetIntPoint(&origin);
  return coefficient.Eval(transformation, origin);
}

#endif
