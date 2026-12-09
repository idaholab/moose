//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "KokkosMaterial.h"

namespace Moose::Kokkos
{

InputParameters
Material::validParams()
{
  InputParameters params = MaterialBase::validParams();
  params += MaterialPropertyInterface::validParams();
  return params;
}

Material::Material(const InputParameters & parameters)
  : MaterialBase(parameters),
    Coupleable(this, false),
    MaterialPropertyInterface(this, blockIDs(), boundaryIDs()),
    _bnd(_material_data_type != Moose::BLOCK_MATERIAL_DATA),
    _neighbor(_material_data_type == Moose::NEIGHBOR_MATERIAL_DATA),
    _deformation(*this),
    _qrule(_bnd ? (_neighbor ? _subproblem.assembly(_tid, 0).qRuleNeighbor()
                             : _subproblem.assembly(_tid, 0).qRuleFace())
                : _subproblem.assembly(_tid, 0).qRule())
{
  for (auto coupled_var : getCoupledMooseVars())
    addMooseVariableDependency(coupled_var);
}

Material::Material(const Material & object)
  : MaterialBase(object),
    Coupleable(object, {}),
    MaterialPropertyInterface(object, {}),
    _bnd(object._bnd),
    _neighbor(object._neighbor),
    _deformation(object._deformation),
    _qrule(object._qrule)
{
}

void
Material::initStatefulProperties(unsigned int)
{
  if ((!_bnd && !_neighbor) || _constant_option == PropertyConstantOption::SUBDOMAIN)
  {
    if (!DispatcherRegistry::hasDeformationUserMethod<ElementInit>(type()))
      return;

    Policy policy(0, numKokkosElements());

    if (!_init_dispatcher)
      _init_dispatcher = buildDeformationDispatcher<ElementInit>();

    _init_dispatcher->parallelFor(policy);
  }
  else if (_bnd && !_neighbor)
  {
    if (!DispatcherRegistry::hasDeformationUserMethod<SideInit>(type()))
      return;

    Policy policy(0, numKokkosElementSides());

    if (!_init_dispatcher)
      _init_dispatcher = buildDeformationDispatcher<SideInit>();

    _init_dispatcher->parallelFor(policy);
  }
  else
  {
    if (!DispatcherRegistry::hasDeformationUserMethod<NeighborInit>(type()))
      return;

    Policy policy(0, numKokkosElementSides());

    if (!_init_dispatcher)
      _init_dispatcher = buildDeformationDispatcher<NeighborInit>();

    _init_dispatcher->parallelFor(policy);
  }
}

void
Material::computeProperties()
{
  if ((!_bnd && !_neighbor) || _constant_option == PropertyConstantOption::SUBDOMAIN)
  {
    Policy policy(0, numKokkosElements());

    if (!_compute_dispatcher)
      _compute_dispatcher = buildComputeDispatcher(Moose::BLOCK_MATERIAL_DATA);

    _compute_dispatcher->parallelFor(policy);
  }
  else if (_bnd && !_neighbor)
  {
    Policy policy(0, numKokkosElementSides());

    if (!_compute_dispatcher)
      _compute_dispatcher = buildComputeDispatcher(Moose::FACE_MATERIAL_DATA);

    _compute_dispatcher->parallelFor(policy);
  }
  else
  {
    Policy policy(0, numKokkosElementSides());

    if (!_compute_dispatcher)
      _compute_dispatcher = buildComputeDispatcher(Moose::NEIGHBOR_MATERIAL_DATA);

    _compute_dispatcher->parallelFor(policy);
  }
}

std::unique_ptr<DispatcherBase>
Material::buildComputeDispatcher(const MaterialDataType data_type)
{
  switch (data_type)
  {
    case Moose::BLOCK_MATERIAL_DATA:
      return buildDeformationDispatcher<ElementCompute>();
    case Moose::FACE_MATERIAL_DATA:
      return buildDeformationDispatcher<SideCompute>();
    default:
      return buildDeformationDispatcher<NeighborCompute>();
  }
}

void
Material::getKokkosMaterialPropertyHook(const std::string & prop_name_in, const unsigned int state)
{
  const auto prop_name =
      _get_suffix.empty()
          ? prop_name_in
          : MooseUtils::join(std::vector<std::string>({prop_name_in, _get_suffix}), "_");

  if (state == 0)
    _requested_props.insert(prop_name);

  registerPropName(prop_name, true, state);
}

} // namespace Moose::Kokkos
