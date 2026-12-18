//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ImmersedNitscheBC.h"
#include "FEProblemBase.h"
#include "ImmersedIGA.h"
#include "MaterialBase.h"
#include "MaterialWarehouse.h"

#include "libmesh/elem.h"

registerMooseObject("ImmersedBoundaryMethodApp", ImmersedNitscheBC);

InputParameters
ImmersedNitscheBC::validParams()
{
  InputParameters params = ImmersedSurfaceKernelBase::validParams();
  params.addClassDescription("Imposes a Dirichlet condition on an immersed surface with "
                             "Nitsche's method.");
  params.addRequiredParam<MooseFunctorName>("value", "Prescribed value g on the surface.");
  params.addParam<MooseFunctorName>(
      "coefficient", 1.0, "Diffusion coefficient k of the operator -div(k grad u).");
  params.addParam<MaterialPropertyName>(
      "coefficient_property",
      "Material property giving the diffusion coefficient k, evaluated at the surface points; "
      "use it instead of 'coefficient' when k depends on the solution, so the Jacobian includes "
      "its derivatives.");
  params.addParam<RealTensorValue>("tensor_coeff",
                                   "Constant diffusivity tensor used by AnisotropicDiffusion.");
  params.addParam<MaterialPropertyName>("tensor_coefficient_property",
                                        "AD tensor diffusivity used by ADMatAnisoDiffusion.");
  MooseEnum formulation("symmetric nonsymmetric", "nonsymmetric");
  params.addParam<MooseEnum>(
      "formulation",
      formulation,
      "Sign of the adjoint term. symmetric is adjoint consistent and gives a symmetric matrix "
      "for a symmetric diffusivity; it needs a penalty above the stability threshold. On a "
      "flow wall it must match the ImmersedINSWall objects on that surface.");
  params.addRangeCheckedParam<Real>(
      "penalty",
      20.0,
      "penalty >= 0",
      "Dimensionless penalty beta of the term beta k / h. The symmetric form loses "
      "coercivity below a threshold set by the discrete trace inequality, measured here at "
      "10 to 20 for splines of degree one and two; for a C0 Lagrange background of degree p "
      "that threshold grows with p^2. A larger penalty reduces the leakage through the "
      "surface and the error of output functionals such as drag, and increases both the "
      "condition number and the error of the wall gradient.");
  return params;
}

ImmersedNitscheBC::ImmersedNitscheBC(const InputParameters & parameters)
  : ImmersedSurfaceKernelBase(parameters),
    _grad_test(_var.gradPhi()),
    _value(getFunctor<ADReal>("value")),
    _coef(getFunctor<ADReal>("coefficient")),
    _coef_prop(isParamValid("coefficient_property")
                   ? &getADMaterialProperty<Real>("coefficient_property")
                   : nullptr),
    _tensor(isParamValid("tensor_coeff") ? &getParam<RealTensorValue>("tensor_coeff") : nullptr),
    _tensor_prop(isParamValid("tensor_coefficient_property")
                     ? &getADMaterialProperty<RealTensorValue>("tensor_coefficient_property")
                     : nullptr),
    _penalty(getParam<Real>("penalty")),
    _adjoint_sign(getParam<MooseEnum>("formulation") == "symmetric" ? 1.0 : -1.0)
{
  if ((_tensor || _tensor_prop) &&
      (_coef_prop || isParamSetByUser("coefficient") || (_tensor && _tensor_prop)))
    paramError("tensor_coeff", "Specify only one scalar or tensor diffusivity source.");
  if (_coef_prop && isParamSetByUser("coefficient"))
    paramError("coefficient_property",
               "Specify at most one of 'coefficient' and "
               "'coefficient_property'.");
}

void
ImmersedNitscheBC::initialSetup()
{
  ImmersedSurfaceKernelBase::initialSetup();
  // The consistency and adjoint fluxes carry the finite cell factor 1 - eps, as the flow wall
  // terms do; it is one without an active ImmersedIGA block.
  _flux_scale = interfaceContrast();
  if (!_coef_prop && !_tensor_prop)
    return;

  const std::string param = _tensor_prop ? "tensor_coefficient_property" : "coefficient_property";
  const auto property_id = _tensor_prop ? _tensor_prop->id() : _coef_prop->id();
  // SUBDOMAIN caches ordinary quadrature values and skips computeProperties() on the
  // arbitrary Dirac rule. Inspect only the provider requested by this kernel on its blocks.
  const auto & warehouse = _fe_problem.getMaterialWarehouse();
  for (const auto & [block, materials] : warehouse.getActiveBlockObjects(_tid))
    if (hasBlocks(block))
      for (const auto & material : materials)
        if (material->getSuppliedPropIDs().count(property_id) &&
            material->isParamValid("constant_on") &&
            material->getParam<MooseEnum>("constant_on") == "SUBDOMAIN")
          paramError(param,
                     "Material '",
                     material->name(),
                     "' provides '",
                     _fe_problem.getMaterialPropertyRegistry().getName(property_id),
                     "' with constant_on = SUBDOMAIN, which does not populate arbitrary Dirac "
                     "quadrature rules. Set constant_on = ELEMENT for a constant coefficient or "
                     "NONE to evaluate it at each point.");
}

ADReal
ImmersedNitscheBC::computeQpResidual()
{
  // The test function loop is innermost, so the point quantities are evaluated once per point;
  // a functor evaluated at an arbitrary point inverts the element map each time
  if (_i == 0)
  {
    const Moose::ElemPointArg arg{_current_elem, _current_point, false};
    const auto state = determineState();
    const ADReal jump = _u[_qp] - _value(arg, state);
    const auto & rule = surfaceRule();
    if (_tensor || _tensor_prop)
    {
      // The adjoint flux is n . K^T grad(v), or grad(v) . K n.
      const auto accumulate = [&](const auto & k)
      {
        ADReal normal_diffusivity = 0;
        for (const auto * sample : rule.samples)
          normal_diffusivity += sample->weight * ((k * sample->normal) * sample->normal);
        _test_coefficient = -_flux_scale * ((k * _grad_u[_qp]) * rule.weighted_normal) +
                            (_penalty / _current_elem->hmax()) * normal_diffusivity * jump;
        _grad_coefficient = (-_flux_scale * _adjoint_sign * jump) * (k * rule.weighted_normal);
      };
      if (_tensor_prop)
        accumulate((*_tensor_prop)[_qp]);
      else
        accumulate(*_tensor);
    }
    else
    {
      const ADReal k = _coef_prop ? (*_coef_prop)[_qp] : _coef(arg, state);
      _test_coefficient = -_flux_scale * k * (_grad_u[_qp] * rule.weighted_normal) +
                          (_penalty * rule.weight / _current_elem->hmax()) * k * jump;
      _grad_coefficient = (-_flux_scale * _adjoint_sign * k * jump) * rule.weighted_normal;
    }
  }
  return _test_coefficient * _test[_i][_qp] + _grad_coefficient * _grad_test[_i][_qp];
}
