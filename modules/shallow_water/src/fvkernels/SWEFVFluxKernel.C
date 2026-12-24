//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SWEFVFluxKernel.h"
#include "Limiter.h"
#include "SystemBase.h"

registerMooseObject("ShallowWaterApp", SWEFVFluxKernel);

InputParameters
SWEFVFluxKernel::validParams()
{
  InputParameters params = FVFluxKernel::validParams();
  params += SWE::fluxParams();
  params.addClassDescription(
      "Well-balanced HLL or HLLC face fluxes of the shallow water equations. The kernel acts on "
      "the water depth variable and assembles the mass and all momentum equations.");
  MooseEnum limiter = Moose::FV::moose_limiter_type;
  limiter = "upwind";
  params.addParam<MooseEnum>(
      "limiter",
      limiter,
      "Limiter of the linear reconstruction of depth, momentum and bed elevation at the faces. "
      "'upwind' uses the cell values (first order).");
  // limited reconstructions use the cell gradients on both sides of a face
  params.set<unsigned short>("ghost_layers") = 2;
  return params;
}

SWEFVFluxKernel::SWEFVFluxKernel(const InputParameters & params)
  : FVFluxKernel(params),
    _h(getFunctor<ADReal>(_var.name())),
    _hu(getFunctor<ADReal>("hu")),
    _hv(getFunctor<ADReal>("hv")),
    _hw(isCoupled("hw") ? &getFunctor<ADReal>("hw") : nullptr),
    _b(getFunctor<ADReal>("bathymetry")),
    _g(getFunctor<ADReal>("gravity")),
    _vars({&_var, getFieldVar("hu", 0), getFieldVar("hv", 0)}),
    _flux_type(getParam<MooseEnum>("flux").getEnum<SWE::FluxType>()),
    _limiter_type(Moose::FV::LimiterType(int(getParam<MooseEnum>("limiter")))),
    _dry_depth(getParam<Real>("dry_depth"))
{
  if (_hw)
  {
    _vars.push_back(getFieldVar("hw", 0));
    // Cell gradients are computed with a single normal per face, which cannot lie in the planes
    // of both adjacent cells of a curved surface. The gradient of a constant field then does not
    // vanish and a linear reconstruction would neither be consistent nor well-balanced.
    if (_limiter_type != Moose::FV::LimiterType::Upwind)
      paramError("limiter",
                 "Only 'upwind' is supported on a surface mesh embedded in three dimensions.");
  }
  else if (_subproblem.mesh().getMesh().spatial_dimension() == 3)
    paramError("hw",
               "On a surface mesh embedded in three dimensions the momentum has three Cartesian "
               "components and 'hw' must be provided.");

  for (const auto * const var : _vars)
    if (!var->isFV() || var->kind() != Moose::VarKindType::VAR_SOLVER)
      paramError("variable",
                 "The water depth and the momentum components must be finite volume solution "
                 "variables.");
}

ADReal
SWEFVFluxKernel::computeQpResidual()
{
  mooseError("SWEFVFluxKernel assembles its residuals in assemble()");
}

void
SWEFVFluxKernel::computeResidual(const FaceInfo & fi)
{
  assemble(fi, Assemble::RESIDUAL);
}

void
SWEFVFluxKernel::computeJacobian(const FaceInfo & fi)
{
  assemble(fi, Assemble::JACOBIAN);
}

void
SWEFVFluxKernel::computeResidualAndJacobian(const FaceInfo & fi)
{
  assemble(fi, Assemble::BOTH);
}

SWE::State<ADReal>
SWEFVFluxKernel::faceState(const Moose::FaceArg & face, const Moose::StateArg & time) const
{
  using std::max;
  return {max(_h(face, time), ADReal(0)),
          {_hu(face, time), _hv(face, time), _hw ? (*_hw)(face, time) : ADReal(0)},
          _b(face, time)};
}

SWE::State<ADReal>
SWEFVFluxKernel::elemState(const Moose::ElemArg & elem, const Moose::StateArg & time) const
{
  return {_h(elem, time),
          {_hu(elem, time), _hv(elem, time), _hw ? (*_hw)(elem, time) : ADReal(0)},
          _b(elem, time)};
}

bool
SWEFVFluxKernel::nearDry(const Elem & elem, const Moose::StateArg & time) const
{
  // A cell outside the blocks of the depth variable, such as land next to a block-restricted
  // ocean, counts as dry: the limited reconstruction would evaluate the variables there.
  const auto dry = [&](const Elem & e)
  {
    return !_var.hasBlocks(e.subdomain_id()) ||
           MetaPhysicL::raw_value(_h(makeElemArg(&e), time)) <= _dry_depth;
  };

  if (dry(elem))
    return true;
  for (const auto * const neighbor : elem.neighbor_ptr_range())
    if (neighbor && neighbor != libMesh::remote_elem && dry(*neighbor))
      return true;
  return false;
}

void
SWEFVFluxKernel::assemble(const FaceInfo & fi, const Assemble what)
{
  if (skipForBoundary(fi))
    return;

  _face_info = &fi;
  _normal = fi.normal();
  _face_type = fi.faceType(std::make_pair(_var.number(), _var.sys().number()));
  if (_face_type != FaceInfo::VarFaceNeighbors::BOTH)
    mooseError("The shallow water variables must be defined on both sides of every face that has "
               "no boundary condition.");

  // face states reconstructed from the element and from the neighbor side
  const auto time = determineState();
  // The depth is clipped at the bed in dry cells, so near them the gradients of depth and bed
  // elevation no longer cancel for a flat free surface. The limited reconstruction of a face
  // draws on the neighbors of both adjacent cells, so if any of those is dry the face uses the
  // cell values, which keeps a wet-dry front well-balanced.
  const auto limiter = (_limiter_type != Moose::FV::LimiterType::Upwind &&
                        (nearDry(fi.elem(), time) || nearDry(fi.neighbor(), time)))
                           ? Moose::FV::LimiterType::Upwind
                           : _limiter_type;
  auto left = faceState(makeFace(fi, limiter, true, false, &time), time);
  auto right = faceState(makeFace(fi, limiter, false, false, &time), time);
  const auto g = _g(makeCDFace(fi), time);

  const auto elem_state = elemState(elemArg(), time);
  const auto neighbor_state = elemState(neighborArg(), time);
  if (limiter != Moose::FV::LimiterType::Upwind)
  {
    SWE::boundVelocity(left, elem_state, neighbor_state, _dry_depth);
    SWE::boundVelocity(right, elem_state, neighbor_state, _dry_depth);
  }

  const auto [left_star, right_star] = SWE::hydrostaticReconstruction(left, right, _dry_depth);
  const auto frame = SWE::faceFrame(fi, _hw != nullptr);
  const auto flux = SWE::numericalFlux(
      left_star, right_star, g, frame.n_elem, frame.n_neighbor, frame.t, _flux_type, _dry_depth);

  const auto p_elem = SWE::bedSlopePressure(g, elem_state.h, elem_state.b, left, left_star.h);
  const auto p_neighbor =
      SWE::bedSlopePressure(g, neighbor_state.h, neighbor_state.b, right, right_star.h);

  // The normals point out of the element and into the neighbor. Each side receives the momentum
  // flux along its own normal.
  const Real area = fi.faceArea() * fi.faceCoord();
  const ADReal mass_residual = area * flux[0];
  const ADRealVectorValue elem_momentum_residual =
      area * ((flux[1] + p_elem) * frame.n_elem + flux[2] * frame.t);
  const ADRealVectorValue neighbor_momentum_residual =
      -area * ((flux[1] + p_neighbor) * frame.n_neighbor + flux[2] * frame.t);

  const auto add = [&](const Elem & elem, const ADReal & mass, const ADRealVectorValue & momentum)
  {
    for (const auto k : index_range(_vars))
    {
      const std::array<ADReal, 1> residual = {{k == 0 ? mass : momentum(k - 1)}};
      const std::array<dof_id_type, 1> dof = {
          {elem.dof_number(_sys.number(), _vars[k]->number(), 0)}};
      const auto scaling = _vars[k]->scalingFactor();
      switch (what)
      {
        case Assemble::RESIDUAL:
          addResiduals(_assembly, residual, dof, scaling);
          break;
        case Assemble::JACOBIAN:
          addJacobian(_assembly, residual, dof, scaling);
          break;
        case Assemble::BOTH:
          addResidualsAndJacobian(_assembly, residual, dof, scaling);
          break;
      }
    }
  };

  add(fi.elem(), mass_residual, elem_momentum_residual);
  add(fi.neighbor(), -mass_residual, neighbor_momentum_residual);
}
