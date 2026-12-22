//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ArrayInterfaceKernelBase.h"

// MOOSE includes
#include "Assembly.h"
#include "MooseVariableFE.h"
#include "SystemBase.h"
#include "FEProblemBase.h"

#include "libmesh/quadrature.h"

InputParameters
ArrayInterfaceKernelBase::validParams()
{
  InputParameters params = InterfaceKernelBase::validParams();
  params.registerBase("ArrayInterfaceKernel");
  return params;
}

ArrayInterfaceKernelBase::ArrayInterfaceKernelBase(const InputParameters & parameters)
  : InterfaceKernelBase(parameters),
    NeighborMooseVariableInterface<RealEigenVector>(
        this, false, Moose::VarKindType::VAR_SOLVER, Moose::VarFieldType::VAR_FIELD_ARRAY),
    _var(*mooseVariable()),
    _normals(_assembly.normals()),
    _array_normals(_assembly.mappedNormals()),
    _u(_is_implicit ? _var.sln() : _var.slnOld()),
    _grad_u(_is_implicit ? _var.gradSln() : _var.gradSlnOld()),
    _phi(_assembly.phiFace(_var)),
    _grad_phi(_assembly.gradPhiFace(_var)),
    _test(_var.phiFace()),
    _grad_test(_var.gradPhiFace()),
    _array_grad_test(_var.arrayGradPhiFace()),
    // neighborVariable() cannot be called before the derived class is constructed, so the system
    // is taken from the first neighbor variable. Derived classes with several neighbor variables
    // require all of them to be in the same system, so any of them will do. A null variable means
    // a constant was passed, which the constructor body rejects before _same_system is used.
    _same_system(getFieldVar("neighbor_var", 0) &&
                 getFieldVar("neighbor_var", 0)->sys().number() == _var.sys().number()),
    _count(_var.count())
{
  // Neighbor variable dependency is added by
  // NeighborCoupleableMooseVariableDependencyIntermediateInterface
  addMooseVariableDependency(mooseVariable());

  if (!parameters.isParamValid("boundary"))
    mooseError(
        "In order to use an interface kernel, you must specify a boundary where it will live.");

  const auto * const neighbor_var = getFieldVar("neighbor_var", 0);
  if (!neighbor_var || neighbor_var->isFV())
    paramError("neighbor_var", "The neighbor variable must be a finite element variable");

  if (!_save_in_strings.empty())
    paramError("save_in",
               "Not supported by array interface kernels. Add this object's residual to a tagged "
               "vector with 'extra_vector_tags' instead.");
  if (!_diag_save_in_strings.empty())
    paramError("diag_save_in",
               "Not supported by array interface kernels. Add this object's Jacobian to a tagged "
               "matrix with 'extra_matrix_tags' instead.");

  _has_primary_residuals_saved_in = false;
  _has_secondary_residuals_saved_in = false;
  _has_primary_jacobians_saved_in = false;
  _has_secondary_jacobians_saved_in = false;
}

void
ArrayInterfaceKernelBase::computeElemNeighResidual(Moose::DGResidualType type)
{
  const bool is_elem = (type == Moose::Element);
  const auto ntest = is_elem ? _var.phiFaceSize() : neighborVariable().phiFaceNeighborSize();

  if (is_elem)
    prepareVectorTag(_assembly, _var.number());
  else
    prepareVectorTagNeighbor(_assembly, neighborVariable().number());

  const auto nrows = is_elem ? _count : neighborVariable().count();
  _work_vector.resize(nrows);

  for (_qp = 0; _qp < _qrule->n_points(); _qp++)
  {
    initQpResidual(type);
    for (_i = 0; _i < ntest; _i++)
    {
      _work_vector.setZero();
      computeQpResidual(type, _work_vector);
      mooseAssert(_work_vector.size() == nrows,
                  "Size of local residual is not equal to the number of array variable compoments");
      _work_vector *= _JxW[_qp] * _coord[_qp];
      _assembly.saveLocalArrayResidual(_local_re, _i, ntest, _work_vector);
    }
  }

  accumulateTaggedLocalResidual();
}

void
ArrayInterfaceKernelBase::computeResidual()
{
  // Skip the side that has the interface variables on the wrong elements; see the comment in
  // InterfaceKernelTempl::computeResidual
  if (!_var.activeOnSubdomain(_current_elem->subdomain_id()) ||
      !neighborVariable().activeOnSubdomain(_neighbor_elem->subdomain_id()))
    return;

  precalculateResidual();

  computeElemNeighResidual(Moose::Element);

  // This also prevents computing a residual if the neighbor variable is auxiliary
  if (_same_system)
    computeElemNeighResidual(Moose::Neighbor);
}

void
ArrayInterfaceKernelBase::computeElemNeighJacobianBlock(Moose::DGJacobianType type,
                                                        const MooseVariableFEBase & jvar,
                                                        const bool interface_jvar)
{
  const bool elem_row = (type == Moose::ElementElement || type == Moose::ElementNeighbor);
  const bool elem_col = (type == Moose::ElementElement || type == Moose::NeighborElement);
  const unsigned int ivar = elem_row ? _var.number() : neighborVariable().number();
  const auto ntest = elem_row ? _var.phiFaceSize() : neighborVariable().phiFaceNeighborSize();
  const auto nphi = elem_col ? jvar.phiFaceSize() : jvar.phiFaceNeighborSize();

  if (type == Moose::ElementElement)
    prepareMatrixTag(_assembly, ivar, jvar.number());
  else
    prepareMatrixTagNeighbor(_assembly, ivar, jvar.number(), type);

  // Skip the computation if jvar does not live on the current side
  if (_local_ke.m() == 0 || _local_ke.n() == 0 || nphi == 0)
    return;

  for (_qp = 0; _qp < _qrule->n_points(); _qp++)
  {
    if (interface_jvar)
      initQpJacobian(type);
    else
      initQpOffDiagJacobian(type, jvar);
    for (_i = 0; _i < ntest; _i++)
      for (_j = 0; _j < nphi; _j++)
      {
        _work_matrix = computeQpArrayOffDiagJacobian(type, jvar) * _JxW[_qp] * _coord[_qp];
        _assembly.saveFullLocalArrayJacobian(
            _local_ke, _i, ntest, _j, nphi, ivar, jvar.number(), _work_matrix);
      }
  }

  accumulateTaggedLocalMatrix();
}

void
ArrayInterfaceKernelBase::computeElemNeighJacobian(Moose::DGJacobianType type)
{
  const bool elem_col = (type == Moose::ElementElement || type == Moose::NeighborElement);
  computeElemNeighJacobianBlock(type, elem_col ? _var : neighborVariable(), true);
}

void
ArrayInterfaceKernelBase::computeOffDiagElemNeighJacobian(Moose::DGJacobianType type,
                                                          const MooseVariableFEBase & jvar)
{
  if (jvar.fieldType() == Moose::VarFieldType::VAR_FIELD_VECTOR)
    mooseError("Vector variable cannot be coupled into array interface kernel currently");

  computeElemNeighJacobianBlock(type, jvar, false);
}

RealEigenVector
ArrayInterfaceKernelBase::computeQpArrayJacobian(Moose::DGJacobianType type)
{
  const bool elem_row = (type == Moose::ElementElement || type == Moose::ElementNeighbor);
  return RealEigenVector::Zero(elem_row ? _count : neighborVariable().count());
}

RealEigenMatrix
ArrayInterfaceKernelBase::computeQpArrayOffDiagJacobian(Moose::DGJacobianType type,
                                                        const MooseVariableFEBase & jvar)
{
  const bool elem_row = (type == Moose::ElementElement || type == Moose::ElementNeighbor);
  const auto & row_var =
      elem_row ? static_cast<const MooseVariableFEBase &>(_var) : neighborVariable();
  if (jvar.number() == row_var.number())
    return computeQpArrayJacobian(type).asDiagonal();
  else
    return RealEigenMatrix::Zero(row_var.count(), jvar.count());
}

void
ArrayInterfaceKernelBase::computeJacobian()
{
  // See the comment in InterfaceKernelTempl::computeResidual
  if (!_var.activeOnSubdomain(_current_elem->subdomain_id()) ||
      !neighborVariable().activeOnSubdomain(_neighbor_elem->subdomain_id()))
    return;

  precalculateJacobian();

  computeElemNeighJacobian(Moose::ElementElement);
  if (_same_system)
    computeElemNeighJacobian(Moose::NeighborNeighbor);
}

void
ArrayInterfaceKernelBase::computeElementOffDiagJacobian(const unsigned int jvar_num)
{
  // See the comment in InterfaceKernelTempl::computeResidual
  if (!_var.activeOnSubdomain(_current_elem->subdomain_id()) ||
      !neighborVariable().activeOnSubdomain(_neighbor_elem->subdomain_id()))
    return;

  bool is_jvar_not_interface_var = true;
  if (jvar_num == _var.number())
  {
    precalculateJacobian();
    computeElemNeighJacobian(Moose::ElementElement);
    is_jvar_not_interface_var = false;
  }
  if (jvar_num == neighborVariable().number() && _same_system)
  {
    precalculateJacobian();
    computeElemNeighJacobian(Moose::ElementNeighbor);
    is_jvar_not_interface_var = false;
  }

  if (is_jvar_not_interface_var)
  {
    const auto & jvar = getVariable(jvar_num);
    precalculateOffDiagJacobian(jvar_num);
    computeOffDiagElemNeighJacobian(Moose::ElementElement, jvar);
    computeOffDiagElemNeighJacobian(Moose::ElementNeighbor, jvar);
  }
}

void
ArrayInterfaceKernelBase::computeNeighborOffDiagJacobian(const unsigned int jvar_num)
{
  // See the comment in InterfaceKernelTempl::computeResidual
  if (!_var.activeOnSubdomain(_current_elem->subdomain_id()) ||
      !neighborVariable().activeOnSubdomain(_neighbor_elem->subdomain_id()))
    return;

  // We don't care about any contribution to the neighbor Jacobian rows if it's not in the system
  // we are currently working with (the variable's system)
  if (!_same_system)
    return;

  bool is_jvar_not_interface_var = true;
  if (jvar_num == _var.number())
  {
    precalculateJacobian();
    computeElemNeighJacobian(Moose::NeighborElement);
    is_jvar_not_interface_var = false;
  }
  if (jvar_num == neighborVariable().number())
  {
    precalculateJacobian();
    computeElemNeighJacobian(Moose::NeighborNeighbor);
    is_jvar_not_interface_var = false;
  }

  if (is_jvar_not_interface_var)
  {
    const auto & jvar = getVariable(jvar_num);
    precalculateOffDiagJacobian(jvar_num);
    computeOffDiagElemNeighJacobian(Moose::NeighborElement, jvar);
    computeOffDiagElemNeighJacobian(Moose::NeighborNeighbor, jvar);
  }
}

void
ArrayInterfaceKernelBase::computeResidualAndJacobian()
{
  computeResidual();

  if (!isImplicit())
    return;

  for (const auto & [ivariable, jvariable] : _fe_problem.couplingEntries(_tid, _sys.number()))
  {
    if (ivariable->isFV())
      continue;

    const unsigned int ivar = ivariable->number();
    const unsigned int jvar = jvariable->number();

    prepareShapes(jvar);
    prepareNeighborShapes(jvar);

    if (_var.number() == ivar)
      computeElementOffDiagJacobian(jvar);

    if (_same_system)
      if (neighborVariable().number() == ivar)
        computeNeighborOffDiagJacobian(jvar);
  }
}
