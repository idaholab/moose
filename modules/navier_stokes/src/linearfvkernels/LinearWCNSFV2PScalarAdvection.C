//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "LinearWCNSFV2PScalarAdvection.h"
#include "LinearFVGradientManager.h"
#include "MooseLinearVariableFV.h"
#include "NavierStokesMethods.h"

registerMooseObject("NavierStokesApp", LinearWCNSFV2PScalarAdvection);

InputParameters
LinearWCNSFV2PScalarAdvection::validParams()
{
  InputParameters params = LinearFVScalarAdvection::validParams();
  params.addClassDescription(
      "Represents the matrix and right hand side contributions of the advection of the dispersed "
      "phase fraction of a two-phase mixture, carried by the mixture flux and by the drift of the "
      "dispersed phase relative to the mixture.");
  params.addParam<MooseFunctorName>(
      "density",
      "Density multiplying the advective fluxes, so that the conservative form "
      "div(rho alpha u_d) is assembled instead of div(alpha u_d). For the dispersed phase mass "
      "balance this is the dispersed phase density, not the mixture density the Rhie-Chow mass "
      "flux carries. The matching 'factor' must be set on the time derivative kernel, and every "
      "other kernel on this variable must carry the same density.");
  params.addParam<std::vector<BoundaryName>>(
      "drift_flux_boundaries",
      {},
      "Boundaries across which the relative motion of the phases carries a flux, normally the "
      "inlets and the outlets. The drift flux contributes on these boundaries and on every "
      "internal face, but not on impermeable boundaries such as walls, where the phases cannot "
      "move relative to each other across the wall even though the variable may carry a "
      "boundary condition.");
  params.addRequiredParam<MooseFunctorName>(
      "u_drift",
      "The x component of the drift velocity of the dispersed phase, its velocity relative to the "
      "centre of mass of the mixture. This is not the slip velocity, which is measured against the "
      "continuous phase.");
  params.addParam<MooseFunctorName>("v_drift", "The y component of the drift velocity.");
  params.addParam<MooseFunctorName>("w_drift", "The z component of the drift velocity.");
  return params;
}

LinearWCNSFV2PScalarAdvection::LinearWCNSFV2PScalarAdvection(const InputParameters & params)
  : LinearFVScalarAdvection(params),
    _drift_adv_interp_method(getFVAdvectedInterpolationMethod(
        getParam<InterpolationMethodName>("advected_interp_method_name"))),
    _drift_gradient_field(
        _drift_adv_interp_method.needsGradients()
            ? &_var.requestCellGradients(_drift_adv_interp_method.gradientMethodName())
            : nullptr),
    _density(isParamValid("density") ? &getFunctor<Real>("density") : nullptr),
    _face_density(1.0),
    _drift_face_flux(0.0),
    _u_drift(getFunctor<ADReal>("u_drift")),
    _v_drift(isParamValid("v_drift") ? &getFunctor<ADReal>("v_drift") : nullptr),
    _w_drift(isParamValid("w_drift") ? &getFunctor<ADReal>("w_drift") : nullptr)
{
  NS::checkVectorComponents(
      *this, _subproblem.mesh().dimension(), _v_drift, _w_drift, "v_drift", "w_drift");

  const auto boundary_ids =
      _mesh.getBoundaryIDs(getParam<std::vector<BoundaryName>>("drift_flux_boundaries"));
  _drift_flux_boundaries.insert(boundary_ids.begin(), boundary_ids.end());
}

Real
LinearWCNSFV2PScalarAdvection::computeElemMatrixContribution()
{
  return LinearFVScalarAdvection::computeElemMatrixContribution() +
         _drift_interp_result.weights_matrix.first * _drift_face_flux * _current_face_area;
}

Real
LinearWCNSFV2PScalarAdvection::computeNeighborMatrixContribution()
{
  return LinearFVScalarAdvection::computeNeighborMatrixContribution() +
         _drift_interp_result.weights_matrix.second * _drift_face_flux * _current_face_area;
}

Real
LinearWCNSFV2PScalarAdvection::computeElemRightHandSideContribution()
{
  return LinearFVScalarAdvection::computeElemRightHandSideContribution() +
         _drift_interp_result.rhs_face_value * _drift_face_flux * _current_face_area;
}

Real
LinearWCNSFV2PScalarAdvection::computeNeighborRightHandSideContribution()
{
  return LinearFVScalarAdvection::computeNeighborRightHandSideContribution() -
         _drift_interp_result.rhs_face_value * _drift_face_flux * _current_face_area;
}

void
LinearWCNSFV2PScalarAdvection::setupFaceData(const FaceInfo * face_info)
{
  LinearFVScalarAdvection::setupFaceData(face_info);

  // Turn the volumetric mixture flux into a mass flux. The advected interpolation only uses the
  // sign of the flux, so scaling it after the base class has interpolated leaves that unchanged.
  if (_density)
  {
    const auto face_arg = (_current_face_type == FaceInfo::VarFaceNeighbors::BOTH)
                              ? makeCDFace(*face_info)
                              : singleSidedFaceArg(face_info);
    _face_density = (*_density)(face_arg, determineState());
    _volumetric_face_flux *= _face_density;
  }

  _drift_face_flux = 0.0;

  // The phase fraction is advected at the dispersed phase velocity u_m + u_Md, so the drift has to
  // reach the flux.
  //
  // The drift is added on every face the phase fraction lives on from both sides, and on a
  // boundary face, including one internal to the mesh, only if that boundary is one of the
  // 'drift_flux_boundaries', the inlets and outlets the phase enters and leaves through. On a wall
  // the mixture flux from the Rhie-Chow object is already zero, and a gravity driven drift added
  // there would advect phase straight through the wall, whether or not the boundary carries a
  // condition on the phase fraction: a wall may prescribe the fraction and still let no phase
  // through.
  if (!NS::slipAllowedOnFace(*face_info, _current_face_type, _drift_flux_boundaries))
    return;

  const auto state = determineState();
  // The same face argument as the drift flux kernels, so that the phase and the momentum and
  // energy drift fluxes evaluate their relative velocities at the same point of a face. On a
  // boundary it is evaluated from the side the phase fraction lives on.
  // TODO Add boundary treatment to be able select two-term expansion if desired
  const auto face_arg = (_current_face_type == FaceInfo::VarFaceNeighbors::BOTH)
                            ? makeCDFace(*face_info)
                            : singleSidedFaceArg(face_info);

  const RealVectorValue drift_velocity = MetaPhysicL::raw_value(
      NS::vectorFromComponents(_u_drift, _v_drift, _w_drift, face_arg, state));

  // The drift is held apart from the mixture flux and interpolated on its own terms, so the
  // donor cell it selects is the one the drift itself points away from. Each part is then
  // separately in donor cell form, which is what keeps the pair an M-matrix.
  _drift_face_flux = drift_velocity * face_info->normal();

  // The same density as the mixture flux, so that it multiplies the total phase velocity
  if (_density)
    _drift_face_flux *= _face_density;

  // Only internal faces need advected interpolation results; boundary contributions are handled
  // through the linear FV boundary conditions.
  if (_current_face_type != FaceInfo::VarFaceNeighbors::BOTH)
    return;

  const auto & elem_info = *_current_face_info->elemInfo();
  const auto & neighbor_info = *_current_face_info->neighborInfo();

  // The drift flux is interpolated on its own terms. The flux handed over is the drift alone, so
  // the donor cell it selects is the one the drift itself points away from.
  if (_drift_adv_interp_method.needsGradients())
  {
    mooseAssert(_drift_gradient_field,
                "Gradient field should be registered when gradients are needed.");
    _drift_elem_grad_storage = _drift_gradient_field->gradient(elem_info);
    _drift_neighbor_grad_storage = _drift_gradient_field->gradient(neighbor_info);
  }

  _drift_interp_result =
      _drift_adv_interp_method.advectedInterpolate(*_current_face_info,
                                                   _var.getElemValue(elem_info, state),
                                                   _var.getElemValue(neighbor_info, state),
                                                   &_drift_elem_grad_storage,
                                                   &_drift_neighbor_grad_storage,
                                                   _drift_face_flux);
}

Real
LinearWCNSFV2PScalarAdvection::outwardDriftFaceFlux() const
{
  // The drift flux is taken along the FaceInfo normal, while the boundary contributions need it
  // oriented outward from the active cell, which may be the FaceInfo neighbor
  return (_current_face_type == FaceInfo::VarFaceNeighbors::ELEM) ? _drift_face_flux
                                                                  : -_drift_face_flux;
}

Real
LinearWCNSFV2PScalarAdvection::computeBoundaryMatrixContribution(
    const LinearFVBoundaryCondition & bc)
{
  const auto * const adv_bc = cast_ptr<const LinearFVAdvectionDiffusionBC *>(&bc);
  mooseAssert(adv_bc, "This should be a valid BC!");
  return LinearFVScalarAdvection::computeBoundaryMatrixContribution(bc) +
         adv_bc->computeBoundaryValueMatrixContribution() * outwardDriftFaceFlux() *
             _current_face_area;
}

Real
LinearWCNSFV2PScalarAdvection::computeBoundaryRHSContribution(const LinearFVBoundaryCondition & bc)
{
  const auto * const adv_bc = cast_ptr<const LinearFVAdvectionDiffusionBC *>(&bc);
  mooseAssert(adv_bc, "This should be a valid BC!");
  return LinearFVScalarAdvection::computeBoundaryRHSContribution(bc) -
         adv_bc->computeBoundaryValueRHSContribution() * outwardDriftFaceFlux() *
             _current_face_area;
}
