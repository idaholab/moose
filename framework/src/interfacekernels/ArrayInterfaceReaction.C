//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ArrayInterfaceReaction.h"
#include "FEProblemBase.h"
#include "MooseMesh.h"
#include "VariableSizeMaterialPropertiesInterface.h"

registerMooseObject("MooseApp", ArrayInterfaceReaction);

namespace
{
/// Reaction rate coefficient as a full count x count matrix
RealEigenMatrix
rateMatrix(const MaterialProperty<Real> * const k,
           const MaterialProperty<RealEigenVector> * const k_array,
           const MaterialProperty<RealEigenMatrix> * const k_2d_array,
           const unsigned int qp,
           const unsigned int count)
{
  if (k)
    return RealEigenMatrix::Identity(count, count) * (*k)[qp];
  else if (k_array)
    return (*k_array)[qp].asDiagonal();
  else
    return (*k_2d_array)[qp];
}

/// Reaction rate coefficient applied to the array value \p v
RealEigenVector
applyRate(const MaterialProperty<Real> * const k,
          const MaterialProperty<RealEigenVector> * const k_array,
          const MaterialProperty<RealEigenMatrix> * const k_2d_array,
          const unsigned int qp,
          const RealEigenVector & v)
{
  if (k)
    return (*k)[qp] * v;
  else if (k_array)
    return (*k_array)[qp].cwiseProduct(v);
  else
    return (*k_2d_array)[qp] * v;
}
}

InputParameters
ArrayInterfaceReaction::validParams()
{
  InputParameters params = ArrayInterfaceKernel::validParams();
  params.addRequiredParam<MaterialPropertyName>(
      "forward_rate",
      "Forward reaction rate coefficient on the primary side, can be scalar, vector, or matrix "
      "material property.");
  params.addRequiredParam<MaterialPropertyName>(
      "backward_rate",
      "Backward reaction rate coefficient on the secondary side, can be scalar, vector, or matrix "
      "material property.");
  params.addClassDescription("Implements a reaction to establish ReactionRate=k_f*u-k_b*v "
                             "at interface for array variables.");
  return params;
}

ArrayInterfaceReaction::ArrayInterfaceReaction(const InputParameters & parameters)
  : ArrayInterfaceKernel(parameters),
    _kf(hasMaterialProperty<Real>("forward_rate") ? &getMaterialProperty<Real>("forward_rate")
                                                  : nullptr),
    _kf_array(hasMaterialProperty<RealEigenVector>("forward_rate")
                  ? &getMaterialProperty<RealEigenVector>("forward_rate")
                  : nullptr),
    _kf_2d_array(hasMaterialProperty<RealEigenMatrix>("forward_rate")
                     ? &getMaterialProperty<RealEigenMatrix>("forward_rate")
                     : nullptr),
    _kb(hasNeighborMaterialProperty<Real>("backward_rate")
            ? &getNeighborMaterialProperty<Real>("backward_rate")
            : nullptr),
    _kb_array(hasNeighborMaterialProperty<RealEigenVector>("backward_rate")
                  ? &getNeighborMaterialProperty<RealEigenVector>("backward_rate")
                  : nullptr),
    _kb_2d_array(hasNeighborMaterialProperty<RealEigenMatrix>("backward_rate")
                     ? &getNeighborMaterialProperty<RealEigenMatrix>("backward_rate")
                     : nullptr)
{
  if (_count != _neighbor_count)
    paramError("neighbor_var",
               "The number of components of the neighbor variable (",
               _neighbor_count,
               ") must be equal to that of the primary variable (",
               _count,
               ")");

  if (!_kf && !_kf_array && !_kf_2d_array)
    paramError("forward_rate",
               "Material property is of unsupported type for ArrayInterfaceReaction");
  if (!_kb && !_kb_array && !_kb_2d_array)
    paramError("backward_rate",
               "Material property is of unsupported type for ArrayInterfaceReaction");
}

void
ArrayInterfaceReaction::initialSetup()
{
  std::set<SubdomainID> primary_blocks, secondary_blocks;
  for (const auto bid : boundaryIDs())
  {
    const auto primary = _mesh.getBoundaryConnectedBlocks(bid);
    const auto secondary = _mesh.getBoundaryConnectedSecondaryBlocks(bid);
    primary_blocks.insert(primary.begin(), primary.end());
    secondary_blocks.insert(secondary.begin(), secondary.end());
  }

  if (_kf_array || _kf_2d_array)
    Moose::checkArrayMaterialPropertySize(*this,
                                          _fe_problem.getMaterialWarehouse(),
                                          primary_blocks,
                                          "forward_rate",
                                          _count,
                                          _kf_2d_array);
  if (_kb_array || _kb_2d_array)
    Moose::checkArrayMaterialPropertySize(*this,
                                          _fe_problem.getMaterialWarehouse(),
                                          secondary_blocks,
                                          "backward_rate",
                                          _count,
                                          _kb_2d_array);
}

void
ArrayInterfaceReaction::computeQpResidual(Moose::DGResidualType type, RealEigenVector & residual)
{
  // Same weak form as InterfaceReaction: (test, kf*u - kb*v) for the primary domain and
  // -(test, kf*u - kb*v) for the secondary domain
  const RealEigenVector rate = applyRate(_kf, _kf_array, _kf_2d_array, _qp, _u[_qp]) -
                               applyRate(_kb, _kb_array, _kb_2d_array, _qp, _neighbor_value[_qp]);
  switch (type)
  {
    case Moose::Element:
      residual = _test[_i][_qp] * rate;
      break;

    case Moose::Neighbor:
      residual = -_test_neighbor[_i][_qp] * rate;
      break;
  }
}

RealEigenMatrix
ArrayInterfaceReaction::computeQpArrayOffDiagJacobian(Moose::DGJacobianType type,
                                                      const MooseVariableFEBase & jvar)
{
  const bool primary_jvar = jvar.number() == _var.number();
  const bool secondary_jvar = jvar.number() == _neighbor_var.number();
  switch (type)
  {
    case Moose::ElementElement:
      if (primary_jvar)
        return _test[_i][_qp] * _phi[_j][_qp] *
               rateMatrix(_kf, _kf_array, _kf_2d_array, _qp, _count);
      break;
    case Moose::NeighborNeighbor:
      if (secondary_jvar)
        return _test_neighbor[_i][_qp] * _phi_neighbor[_j][_qp] *
               rateMatrix(_kb, _kb_array, _kb_2d_array, _qp, _count);
      break;
    case Moose::NeighborElement:
      if (primary_jvar)
        return -_test_neighbor[_i][_qp] * _phi[_j][_qp] *
               rateMatrix(_kf, _kf_array, _kf_2d_array, _qp, _count);
      break;
    case Moose::ElementNeighbor:
      if (secondary_jvar)
        return -_test[_i][_qp] * _phi_neighbor[_j][_qp] *
               rateMatrix(_kb, _kb_array, _kb_2d_array, _qp, _count);
      break;
  }
  return ArrayInterfaceKernel::computeQpArrayOffDiagJacobian(type, jvar);
}
