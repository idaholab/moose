//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SWEFVFluxBCBase.h"
#include "SystemBase.h"

InputParameters
SWEFVFluxBCBase::validParams()
{
  InputParameters params = FVFluxBC::validParams();
  params += SWE::fluxParams();
  return params;
}

SWEFVFluxBCBase::SWEFVFluxBCBase(const InputParameters & params)
  : FVFluxBC(params),
    _h(getFunctor<ADReal>(_var.name())),
    _hu(getFunctor<ADReal>("hu")),
    _hv(getFunctor<ADReal>("hv")),
    _hw(isCoupled("hw") ? &getFunctor<ADReal>("hw") : nullptr),
    _b(getFunctor<ADReal>("bathymetry")),
    _g(getFunctor<ADReal>("gravity")),
    _vars({&_var, getFieldVar("hu", 0), getFieldVar("hv", 0)}),
    _flux_type(getParam<MooseEnum>("flux").getEnum<SWE::FluxType>()),
    _dry_depth(getParam<Real>("dry_depth"))
{
  if (_hw)
    _vars.push_back(getFieldVar("hw", 0));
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
SWEFVFluxBCBase::computeQpResidual()
{
  mooseError("Shallow water boundary conditions assemble their residuals in assemble()");
}

void
SWEFVFluxBCBase::computeResidual(const FaceInfo & fi)
{
  assemble(fi, Assemble::RESIDUAL);
}

void
SWEFVFluxBCBase::computeJacobian(const FaceInfo & fi)
{
  assemble(fi, Assemble::JACOBIAN);
}

void
SWEFVFluxBCBase::computeResidualAndJacobian(const FaceInfo & fi)
{
  assemble(fi, Assemble::BOTH);
}

void
SWEFVFluxBCBase::assemble(const FaceInfo & fi, const Assemble what)
{
  using std::max;

  // sets the face type and orients _normal out of the side the variables live on
  updateCurrentFace(fi);
  const bool on_elem_side = _face_type == FaceInfo::VarFaceNeighbors::ELEM;
  const Elem & elem = on_elem_side ? fi.elem() : fi.neighbor();
  const auto frame = SWE::faceFrame(fi, _hw != nullptr);
  const RealVectorValue normal = on_elem_side ? frame.n_elem : RealVectorValue(-frame.n_neighbor);

  // the boundary cell state is used at the face without reconstruction
  const auto time = determineState();
  const Moose::ElemArg elem_arg{&elem, false};
  const auto g = _g(elem_arg, time);
  const SWE::State<ADReal> interior = {
      max(_h(elem_arg, time), ADReal(0)),
      {_hu(elem_arg, time), _hv(elem_arg, time), _hw ? (*_hw)(elem_arg, time) : ADReal(0)},
      _b(elem_arg, time)};
  const auto ghost = ghostState(interior, g, normal, singleSidedFaceArg(&fi), time);

  const auto [interior_star, ghost_star] =
      SWE::hydrostaticReconstruction(interior, ghost, _dry_depth);
  const auto flux = SWE::numericalFlux(
      interior_star, ghost_star, g, normal, normal, frame.t, _flux_type, _dry_depth);
  const auto p = SWE::bedSlopePressure(g, interior.h, interior.b, interior, interior_star.h);

  const Real area = fi.faceArea() * fi.faceCoord();
  const ADReal mass_residual = area * flux[0];
  const ADRealVectorValue momentum_residual = area * ((flux[1] + p) * normal + flux[2] * frame.t);

  for (const auto k : index_range(_vars))
  {
    const std::array<ADReal, 1> residual = {{k == 0 ? mass_residual : momentum_residual(k - 1)}};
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
}
