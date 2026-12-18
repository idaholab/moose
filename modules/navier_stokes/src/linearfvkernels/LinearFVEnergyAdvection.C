//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "LinearFVEnergyAdvection.h"
#include "MooseLinearVariableFV.h"
#include "NSFVUtils.h"
#include "NS.h"

registerMooseObject("NavierStokesApp", LinearFVEnergyAdvection);

InputParameters
LinearFVEnergyAdvection::validParams()
{
  InputParameters params = LinearFVFluxKernel::validParams();
  params.addClassDescription("Represents the matrix and right hand side contributions of an "
                             "advection term for the energy e.g. h=int(cp dT). A user may still "
                             "override what quantity is advected, but the default is enthalpy.");
  MooseEnum advected_quantity("enthalpy temperature", "enthalpy");
  params.addParam<MooseEnum>("advected_quantity", advected_quantity, "The advected quantity");
  params.addParam<MooseFunctorName>(
      "cp",
      "Specific heat, only used when advecting the temperature. May be a constant or a "
      "temperature-independent functor, e.g. the specific heat of a mixture.");
  params.addRequiredParam<UserObjectName>(
      "rhie_chow_user_object",
      "The rhie-chow user-object which is used to determine the face velocity.");
  params += Moose::FV::advectedInterpolationParameter();
  return params;
}

LinearFVEnergyAdvection::LinearFVEnergyAdvection(const InputParameters & params)
  : LinearFVFluxKernel(params),
    _advected_quantity(getParam<MooseEnum>("advected_quantity").getEnum<AdvectedQuantityEnum>()),
    _cp(isParamValid("cp") ? &getFunctor<Real>("cp") : nullptr),
    _face_cp(1.0),
    _mass_flux_provider(getUserObject<RhieChowMassFlux>("rhie_chow_user_object")),
    _advected_interp_coeffs(std::make_pair<Real, Real>(0, 0)),
    _face_mass_flux(0.0)
{
  Moose::FV::setInterpolationMethod(*this, _advected_interp_method, "advected_interp_method");

  if (isParamValid("cp") && _advected_quantity == AdvectedQuantityEnum::ENTHALPY)
    paramError("cp", "cp should not be specified for enthalpy advection");

  if (!isParamValid("cp") && _advected_quantity == AdvectedQuantityEnum::TEMPERATURE)
    paramError("cp", "cp should be specified for temperature advection");

  // The boundary contributions rely on the Rhie-Chow flux being oriented outward from this
  // variable's cell, which only holds if the variable's one-sided faces are one-sided for the
  // flow too.
  _mass_flux_provider.checkBlocks(_var);
}

Real
LinearFVEnergyAdvection::computeElemMatrixContribution()
{
  return _face_cp * _advected_interp_coeffs.first * _face_mass_flux * _current_face_area;
}

Real
LinearFVEnergyAdvection::computeNeighborMatrixContribution()
{
  return _face_cp * _advected_interp_coeffs.second * _face_mass_flux * _current_face_area;
}

Real
LinearFVEnergyAdvection::computeElemRightHandSideContribution()
{
  return 0.0;
}

Real
LinearFVEnergyAdvection::computeNeighborRightHandSideContribution()
{
  return 0.0;
}

Real
LinearFVEnergyAdvection::computeBoundaryMatrixContribution(const LinearFVBoundaryCondition & bc)
{
  const auto * const adv_bc = cast_ptr<const LinearFVAdvectionDiffusionBC *>(&bc);
  mooseAssert(adv_bc, "This should be a valid BC!");

  const auto boundary_value_matrix_contrib = adv_bc->computeBoundaryValueMatrixContribution();

  // Rhie-Chow mass fluxes on one-sided boundary faces are already oriented outward from the
  // active cell, even when the active cell is the FaceInfo neighbor.
  return _face_cp * boundary_value_matrix_contrib * _face_mass_flux * _current_face_area;
}

Real
LinearFVEnergyAdvection::computeBoundaryRHSContribution(const LinearFVBoundaryCondition & bc)
{
  const auto * const adv_bc = cast_ptr<const LinearFVAdvectionDiffusionBC *>(&bc);
  mooseAssert(adv_bc, "This should be a valid BC!");

  const auto boundary_value_rhs_contrib = adv_bc->computeBoundaryValueRHSContribution();
  return -_face_cp * boundary_value_rhs_contrib * _face_mass_flux * _current_face_area;
}

void
LinearFVEnergyAdvection::setupFaceData(const FaceInfo * face_info)
{
  LinearFVFluxKernel::setupFaceData(face_info);

  // Caching the mass flux on the face which will be reused in the advection term's matrix and right
  // hand side contributions
  _face_mass_flux = _mass_flux_provider.getMassFlux(*face_info);

  // Caching the interpolation coefficients so they will be reused for the matrix and right hand
  // side terms
  _advected_interp_coeffs =
      interpCoeffs(_advected_interp_method, *_current_face_info, true, _face_mass_flux);

  // The specific heat is evaluated from the previous iterate's fields, so the equation stays
  // linear in the advected variable even when it is a functor such as a mixture specific heat
  if (_cp)
  {
    const auto face_arg = (_current_face_type == FaceInfo::VarFaceNeighbors::BOTH)
                              ? makeCDFace(*_current_face_info)
                              : singleSidedFaceArg(face_info);
    _face_cp = (*_cp)(face_arg, determineState());
  }
}
