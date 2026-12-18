//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "LinearWCNSFV2PDriftFluxBase.h"
#include "NS.h"

InputParameters
LinearWCNSFV2PDriftFluxBase::validParams()
{
  auto params = LinearFVFluxKernel::validParams();
  params.addRequiredParam<MooseFunctorName>("u_slip", "The slip velocity in the x direction.");
  params.addParam<MooseFunctorName>("v_slip", "The slip velocity in the y direction.");
  params.addParam<MooseFunctorName>("w_slip", "The slip velocity in the z direction.");
  params.addRequiredParam<MooseFunctorName>(NS::dispersed_phase_density,
                                            "Dispersed phase density.");
  params.addParam<MooseFunctorName>(
      "fraction_dispersed", 0.0, "Volume fraction of the dispersed phase.");
  params.addParam<std::vector<BoundaryName>>(
      "drift_flux_boundaries",
      {},
      "Boundaries across which the relative motion of the phases carries a flux, normally the "
      "inlets and the outlets. The drift flux contributes on these boundaries and on every "
      "internal face, but not on impermeable boundaries such as walls, where the phases cannot "
      "move relative to each other across the wall even though the variable may carry a "
      "boundary condition.");
  return params;
}

LinearWCNSFV2PDriftFluxBase::LinearWCNSFV2PDriftFluxBase(const InputParameters & params)
  : LinearFVFluxKernel(params),
    _dim(_subproblem.mesh().dimension()),
    _f_d(getFunctor<Real>("fraction_dispersed")),
    _rho_d(getFunctor<Real>(NS::dispersed_phase_density)),
    _u_slip(getFunctor<Real>("u_slip")),
    _v_slip(isParamValid("v_slip") ? &getFunctor<Real>("v_slip") : nullptr),
    _w_slip(isParamValid("w_slip") ? &getFunctor<Real>("w_slip") : nullptr),
    _boundary_normal_factor(1.0)
{
  NS::checkVectorComponents(*this, _dim, _v_slip, _w_slip, "v_slip", "w_slip");

  const auto boundary_ids =
      _mesh.getBoundaryIDs(getParam<std::vector<BoundaryName>>("drift_flux_boundaries"));
  _drift_flux_boundaries.insert(boundary_ids.begin(), boundary_ids.end());
}

void
LinearWCNSFV2PDriftFluxBase::setupFaceData(const FaceInfo * face_info)
{
  LinearFVFluxKernel::setupFaceData(face_info);
  _boundary_normal_factor = (_current_face_type == FaceInfo::VarFaceNeighbors::ELEM) ? 1.0 : -1.0;
}

Moose::FaceArg
LinearWCNSFV2PDriftFluxBase::currentFaceArg() const
{
  if (!Moose::FV::onBoundary(*this, *_current_face_info))
    return makeCDFace(*_current_face_info);

  // The boundary is determined by this kernel's blocks, which may be fewer than the velocity
  // variable's, so the face is sided by this kernel's blocks rather than by the variable.
  const bool elem_is_inside = hasBlocks(_current_face_info->elemPtr()->subdomain_id());
  return {_current_face_info,
          Moose::FV::LimiterType::CentralDifference,
          elem_is_inside,
          false,
          elem_is_inside ? _current_face_info->elemPtr() : _current_face_info->neighborPtr(),
          nullptr};
}
