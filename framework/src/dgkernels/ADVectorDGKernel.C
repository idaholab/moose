//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ADVectorDGKernel.h"
#include "Assembly.h"
#include "MooseVariableFE.h"
#include "SubProblem.h"
#include "ADUtils.h"

InputParameters
ADVectorDGKernel::validParams()
{
  InputParameters params = DGKernelBase::validParams();
  // save_in and diag_save_in are deprecated in favor of the tagging system (extra_vector_tags with
  // a TagVectorAux, extra_matrix_tags with a TagMatrixAux) and are not supported here
  params.suppressParameter<std::vector<AuxVariableName>>("save_in");
  params.suppressParameter<std::vector<AuxVariableName>>("diag_save_in");
  params.addClassDescription(
      "Base class for DG kernels on vector variables making use of automatic differentiation");
  return params;
}

ADVectorDGKernel::ADVectorDGKernel(const InputParameters & parameters)
  : DGKernelBase(parameters),
    NeighborMooseVariableInterface(
        this, false, Moose::VarKindType::VAR_SOLVER, Moose::VarFieldType::VAR_FIELD_VECTOR),
    _var(*mooseVariable()),
    _test(_var.phiFace()),
    _test_neighbor(_var.phiFaceNeighbor()),
    _u(_var.adSln()),
    _u_neighbor(_var.adSlnNeighbor())
{
  _subproblem.haveADObjects(true);

  addMooseVariableDependency(mooseVariable());
}

template <bool is_ad>
void
ADVectorDGKernel::computeSideResiduals(Moose::DGResidualType type,
                                       std::vector<GenericReal<is_ad>> & residuals)
{
  const VectorVariableTestValue & test_space = type == Moose::Element ? _test : _test_neighbor;

  residuals.assign(test_space.size(), 0);

  precalculateResidual();
  for (const auto qp : make_range(_qrule->n_points()))
  {
    _qp = qp;
    const Real weight = _JxW[_qp] * _coord[_qp];
    precomputeQpResidual(type);
    for (const auto i : index_range(test_space))
    {
      _i = i;
      // for the residual, the raw value avoids the AD multiplications
      if constexpr (is_ad)
        residuals[_i] += weight * computeQpResidual(type);
      else
        residuals[_i] += weight * MetaPhysicL::raw_value(computeQpResidual(type));
    }
  }
}

void
ADVectorDGKernel::computeElemNeighResidual(Moose::DGResidualType type)
{
  if (type == Moose::Element)
    prepareVectorTag(_assembly, _var.number());
  else
    prepareVectorTagNeighbor(_assembly, _var.number());

  std::vector<Real> residuals;
  computeSideResiduals<false>(type, residuals);
  for (const auto i : index_range(residuals))
    _local_re(i) += residuals[i];

  accumulateTaggedLocalResidual();
}

void
ADVectorDGKernel::addSideJacobian(Moose::DGJacobianType type)
{
  mooseAssert(type == Moose::ElementElement || type == Moose::NeighborNeighbor,
              "With AD you should need one call per side");

  std::vector<ADReal> residuals;
  computeSideResiduals<true>(type == Moose::ElementElement ? Moose::Element : Moose::Neighbor,
                             residuals);

  addJacobian(_assembly,
              residuals,
              type == Moose::ElementElement ? _var.dofIndices() : _var.dofIndicesNeighbor(),
              _var.scalingFactor());
}

void
ADVectorDGKernel::computeJacobian()
{
  // AD only needs to do one computation for one variable because it does the derivatives all at
  // once
  if (!excludeBoundary())
  {
    computeElemNeighJacobian(Moose::ElementElement);
    computeElemNeighJacobian(Moose::NeighborNeighbor);
  }
}

void
ADVectorDGKernel::computeElemNeighJacobian(Moose::DGJacobianType type)
{
  addSideJacobian(type);
}

void
ADVectorDGKernel::computeOffDiagJacobian(const unsigned int jvar_num)
{
  // AD only needs to do one computation for one variable because it does the derivatives all at
  // once
  if (!excludeBoundary() && jvar_num == _var.number())
  {
    const auto & jvar = getVariable(jvar_num);
    computeOffDiagElemNeighJacobian(Moose::ElementElement, jvar);
    computeOffDiagElemNeighJacobian(Moose::NeighborNeighbor, jvar);
  }
}

void
ADVectorDGKernel::computeOffDiagElemNeighJacobian(Moose::DGJacobianType type,
                                                  const MooseVariableFEBase &)
{
  addSideJacobian(type);
}
