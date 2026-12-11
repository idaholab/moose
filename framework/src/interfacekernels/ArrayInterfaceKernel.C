//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ArrayInterfaceKernel.h"

// MOOSE includes
#include "Assembly.h"
#include "MooseVariableFE.h"
#include "SystemBase.h"
#include "FEProblemBase.h"

#include "libmesh/quadrature.h"

InputParameters
ArrayInterfaceKernel::validParams()
{
  InputParameters params = InterfaceKernelBase::validParams();
  params.registerBase("ArrayInterfaceKernel");
  return params;
}

ArrayInterfaceKernel::ArrayInterfaceKernel(const InputParameters & parameters)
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
    _neighbor_var(*getVarHelper<ArrayMooseVariable>("neighbor_var", 0)),
    _neighbor_value(_is_implicit ? _neighbor_var.slnNeighbor() : _neighbor_var.slnOldNeighbor()),
    _grad_neighbor_value(_is_implicit ? _neighbor_var.gradSlnNeighbor()
                                      : _neighbor_var.gradSlnOldNeighbor()),
    _phi_neighbor(_assembly.phiFaceNeighbor(_neighbor_var)),
    _grad_phi_neighbor(_assembly.gradPhiFaceNeighbor(_neighbor_var)),
    _test_neighbor(_neighbor_var.phiFaceNeighbor()),
    _grad_test_neighbor(_neighbor_var.gradPhiFaceNeighbor()),
    _array_grad_test_neighbor(_neighbor_var.arrayGradPhiFaceNeighbor()),
    _same_system(_var.sys().number() == _neighbor_var.sys().number()),
    _count(_var.count()),
    _neighbor_count(_neighbor_var.count())
{
  // Neighbor variable dependency is added by
  // NeighborCoupleableMooseVariableDependencyIntermediateInterface
  addMooseVariableDependency(mooseVariable());

  if (!parameters.isParamValid("boundary"))
    mooseError(
        "In order to use an interface kernel, you must specify a boundary where it will live.");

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
ArrayInterfaceKernel::computeElemNeighResidual(Moose::DGResidualType type)
{
  const bool is_elem = (type == Moose::Element);
  const ArrayVariableTestValue & test_space = is_elem ? _test : _test_neighbor;

  if (is_elem)
    prepareVectorTag(_assembly, _var.number());
  else
    prepareVectorTagNeighbor(_assembly, _neighbor_var.number());

  _work_vector.resize(is_elem ? _count : _neighbor_count);

  for (_qp = 0; _qp < _qrule->n_points(); _qp++)
  {
    initQpResidual(type);
    for (_i = 0; _i < test_space.size(); _i++)
    {
      _work_vector.setZero();
      computeQpResidual(type, _work_vector);
      mooseAssert(_work_vector.size() == (is_elem ? _count : _neighbor_count),
                  "Size of local residual is not equal to the number of array variable compoments");
      _work_vector *= _JxW[_qp] * _coord[_qp];
      _assembly.saveLocalArrayResidual(_local_re, _i, test_space.size(), _work_vector);
    }
  }

  accumulateTaggedLocalResidual();
}

void
ArrayInterfaceKernel::computeResidual()
{
  // Skip the side that has the interface variables on the wrong elements; see the comment in
  // InterfaceKernelTempl::computeResidual
  if (!_var.activeOnSubdomain(_current_elem->subdomain_id()) ||
      !_neighbor_var.activeOnSubdomain(_neighbor_elem->subdomain_id()))
    return;

  precalculateResidual();

  computeElemNeighResidual(Moose::Element);

  // This also prevents computing a residual if the neighbor variable is auxiliary
  if (_same_system)
    computeElemNeighResidual(Moose::Neighbor);
}

void
ArrayInterfaceKernel::computeElemNeighJacobianBlock(Moose::DGJacobianType type,
                                                    const MooseVariableFEBase & jvar,
                                                    const bool interface_jvar)
{
  const bool elem_row = (type == Moose::ElementElement || type == Moose::ElementNeighbor);
  const bool elem_col = (type == Moose::ElementElement || type == Moose::NeighborElement);
  const unsigned int ivar = elem_row ? _var.number() : _neighbor_var.number();
  const auto & test_space = elem_row ? _test : _test_neighbor;
  const auto ntest = test_space.size();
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
ArrayInterfaceKernel::computeElemNeighJacobian(Moose::DGJacobianType type)
{
  const bool elem_col = (type == Moose::ElementElement || type == Moose::NeighborElement);
  computeElemNeighJacobianBlock(type, elem_col ? _var : _neighbor_var, true);
}

void
ArrayInterfaceKernel::computeOffDiagElemNeighJacobian(Moose::DGJacobianType type,
                                                      const MooseVariableFEBase & jvar)
{
  if (jvar.fieldType() == Moose::VarFieldType::VAR_FIELD_VECTOR)
    mooseError("Vector variable cannot be coupled into array interface kernel currently");

  computeElemNeighJacobianBlock(type, jvar, false);
}

RealEigenVector
ArrayInterfaceKernel::computeQpArrayJacobian(Moose::DGJacobianType type)
{
  const bool elem_row = (type == Moose::ElementElement || type == Moose::ElementNeighbor);
  return RealEigenVector::Zero(elem_row ? _count : _neighbor_count);
}

RealEigenMatrix
ArrayInterfaceKernel::computeQpArrayOffDiagJacobian(Moose::DGJacobianType type,
                                                    const MooseVariableFEBase & jvar)
{
  const bool elem_row = (type == Moose::ElementElement || type == Moose::ElementNeighbor);
  const auto & row_var = elem_row ? _var : _neighbor_var;
  if (jvar.number() == row_var.number())
    return computeQpArrayJacobian(type).asDiagonal();
  else
    return RealEigenMatrix::Zero(row_var.count(), jvar.count());
}

void
ArrayInterfaceKernel::computeJacobian()
{
  // See the comment in InterfaceKernelTempl::computeResidual
  if (!_var.activeOnSubdomain(_current_elem->subdomain_id()) ||
      !_neighbor_var.activeOnSubdomain(_neighbor_elem->subdomain_id()))
    return;

  precalculateJacobian();

  computeElemNeighJacobian(Moose::ElementElement);
  if (_same_system)
    computeElemNeighJacobian(Moose::NeighborNeighbor);
}

void
ArrayInterfaceKernel::computeElementOffDiagJacobian(const unsigned int jvar_num)
{
  // See the comment in InterfaceKernelTempl::computeResidual
  if (!_var.activeOnSubdomain(_current_elem->subdomain_id()) ||
      !_neighbor_var.activeOnSubdomain(_neighbor_elem->subdomain_id()))
    return;

  bool is_jvar_not_interface_var = true;
  if (jvar_num == _var.number())
  {
    precalculateJacobian();
    computeElemNeighJacobian(Moose::ElementElement);
    is_jvar_not_interface_var = false;
  }
  if (jvar_num == _neighbor_var.number() && _same_system)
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
ArrayInterfaceKernel::computeNeighborOffDiagJacobian(const unsigned int jvar_num)
{
  // See the comment in InterfaceKernelTempl::computeResidual
  if (!_var.activeOnSubdomain(_current_elem->subdomain_id()) ||
      !_neighbor_var.activeOnSubdomain(_neighbor_elem->subdomain_id()))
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
  if (jvar_num == _neighbor_var.number())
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
ArrayInterfaceKernel::computeResidualAndJacobian()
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
      if (_neighbor_var.number() == ivar)
        computeNeighborOffDiagJacobian(jvar);
  }
}
