//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMVectorFEInnerProductIntegralPostprocessor.h"
#include "MFEMProblem.h"

registerMooseObject("MooseApp", MFEMVectorFEInnerProductIntegralPostprocessor);

InputParameters
MFEMVectorFEInnerProductIntegralPostprocessor::validParams()
{
  InputParameters params = MFEMPostprocessor::validParams();
  params += MFEMBlockRestrictable::validParams();
  params.addClassDescription(
      "Calculates the integral of the inner product of two vector variables within a subdomain.");
  params.addParam<MFEMScalarCoefficientName>(
      "coefficient", "1.", "Name of optional scalar coefficient to scale integrand by.");
  MFEMExecutedObject::addRequiredDependencyParam<VariableName>(
      params, "primal_variable", "Name of the first vector variable in the inner product.");
  MFEMExecutedObject::addRequiredDependencyParam<VariableName>(
      params, "dual_variable", "Name of the second vector variable in the inner product.");
  return params;
}

MFEMVectorFEInnerProductIntegralPostprocessor::MFEMVectorFEInnerProductIntegralPostprocessor(
    const InputParameters & parameters)
  : MFEMPostprocessor(parameters),
    MFEMBlockRestrictable(
        parameters,
        getMFEMProblem().getMFEMVariableMesh(getParam<VariableName>("primal_variable"))),
    _primal_var(*getMFEMProblem().getGridFunction(getParam<VariableName>("primal_variable"))),
    _scaled_dual_var_coef(getScalarCoefficient("coefficient"),
                          getVectorCoefficientByName(getParam<VariableName>("dual_variable"))),
    _subdomain_integrator(_primal_var.ParFESpace()),
    _primal_var_sequence(_primal_var.GetSequence())
{
  if (isSubdomainRestricted())
    _subdomain_integrator.AddDomainIntegrator(
        new mfem::VectorFEDomainLFIntegrator(_scaled_dual_var_coef), getSubdomainMarkers());
  else
    _subdomain_integrator.AddDomainIntegrator(
        new mfem::VectorFEDomainLFIntegrator(_scaled_dual_var_coef));
}

void
MFEMVectorFEInnerProductIntegralPostprocessor::execute()
{
  // Resize the linear form if the primal variable's FE space has been updated since the last call,
  // e.g. after mesh refinement
  if (const long sequence = _primal_var.GetSequence(); sequence != _primal_var_sequence)
  {
    _primal_var_sequence = sequence;
    _subdomain_integrator.Update();
  }
  _subdomain_integrator.Assemble();
  _integral = _subdomain_integrator(_primal_var);
}

PostprocessorValue
MFEMVectorFEInnerProductIntegralPostprocessor::getValue() const
{
  return _integral;
}

#endif
