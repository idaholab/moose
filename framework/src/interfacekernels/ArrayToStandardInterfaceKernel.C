//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ArrayToStandardInterfaceKernel.h"

// MOOSE includes
#include "Assembly.h"
#include "SystemBase.h"
#include "FEProblemBase.h"

#include "libmesh/quadrature.h"

InputParameters
ArrayToStandardInterfaceKernel::validParams()
{
  InputParameters params = ArrayInterfaceKernelBase::validParams();
  params.addClassDescription("Base class for interface kernels with an array variable on the "
                             "primary side and one or more standard variables on the secondary "
                             "side.");
  return params;
}

ArrayToStandardInterfaceKernel::ArrayToStandardInterfaceKernel(const InputParameters & parameters)
  : ArrayInterfaceKernelBase(parameters),
    _neighbor_standard_vars(getStandardNeighborVariables()),
    _neighbor_count(_neighbor_standard_vars.size()),
    _neighbor_value(_stacked_neighbor_value),
    _grad_neighbor_value(_stacked_grad_neighbor_value),
    // The neighbor variables share the shape functions, so those of the first neighbor variable
    // serve all neighbor variables
    _phi_neighbor(_assembly.phiFaceNeighbor(*_neighbor_standard_vars[0])),
    _grad_phi_neighbor(_assembly.gradPhiFaceNeighbor(*_neighbor_standard_vars[0])),
    _test_neighbor(_neighbor_standard_vars[0]->phiFaceNeighbor()),
    _grad_test_neighbor(_neighbor_standard_vars[0]->gradPhiFaceNeighbor())
{
  // The solution states are requested here, before the neighbor values are needed
  for (const auto * const var : _neighbor_standard_vars)
  {
    _standard_neighbor_values.push_back(_is_implicit ? &var->slnNeighbor()
                                                     : &var->slnOldNeighbor());
    _standard_grad_neighbor_values.push_back(_is_implicit ? &var->gradSlnNeighbor()
                                                          : &var->gradSlnOldNeighbor());
  }
}

std::vector<const MooseVariable *>
ArrayToStandardInterfaceKernel::getStandardNeighborVariables() const
{
  std::vector<const MooseVariable *> vars;
  for (const auto i : make_range(coupledComponents("neighbor_var")))
  {
    const auto * const var = dynamic_cast<const MooseVariable *>(getFieldVar("neighbor_var", i));
    if (!var)
      paramError("neighbor_var",
                 "Only standard variables can be given as the neighbor variables. Use an "
                 "ArrayInterfaceKernel for an array neighbor variable.");
    vars.push_back(var);
  }

  const auto * const first = vars[0];
  for (const auto * const var : vars)
  {
    if (var->feType() != first->feType())
      paramError("neighbor_var",
                 "The neighbor variables '",
                 first->name(),
                 "' and '",
                 var->name(),
                 "' must have the same finite element type");
    if (var->activeSubdomains() != first->activeSubdomains())
      paramError("neighbor_var",
                 "The neighbor variables '",
                 first->name(),
                 "' and '",
                 var->name(),
                 "' must be defined on the same blocks");
    if (var->sys().number() != first->sys().number())
      paramError("neighbor_var",
                 "The neighbor variables '",
                 first->name(),
                 "' and '",
                 var->name(),
                 "' must belong to the same system");
  }

  return vars;
}

bool
ArrayToStandardInterfaceKernel::isNeighborVariable(const unsigned int sys_num,
                                                   const unsigned int var_num) const
{
  const auto k = neighborVariableIndex(var_num);
  if (k == libMesh::invalid_uint)
    return false;
  // in case the system index passed did not match the system of the neighbor variable
  return _neighbor_standard_vars[k]->sys().number() == sys_num;
}

unsigned int
ArrayToStandardInterfaceKernel::neighborVariableIndex(const unsigned int var_num) const
{
  for (const auto k : index_range(_neighbor_standard_vars))
    // we impose for all the neighbors to be in the same system so we
    // don't need to worry about multiple variables with the same number in different systems
    if (_neighbor_standard_vars[k]->number() == var_num)
      return k;
  return libMesh::invalid_uint;
}

void
ArrayToStandardInterfaceKernel::stackNeighborValues()
{
  const auto nqp = _qrule->n_points();
  _stacked_neighbor_value.resize(nqp);
  _stacked_grad_neighbor_value.resize(nqp);
  for (const auto qp : make_range(nqp))
  {
    _stacked_neighbor_value[qp].resize(_neighbor_count);
    _stacked_grad_neighbor_value[qp].resize(_neighbor_count, Moose::dim);
    for (const auto k : index_range(_standard_neighbor_values))
    {
      _stacked_neighbor_value[qp](k) = (*_standard_neighbor_values[k])[qp];
      for (const auto d : make_range(Moose::dim))
        _stacked_grad_neighbor_value[qp](k, d) = (*_standard_grad_neighbor_values[k])[qp](d);
    }
  }
}

void
ArrayToStandardInterfaceKernel::computeElemNeighResidual(Moose::DGResidualType type)
{
  const bool is_elem = (type == Moose::Element);
  const auto ntest = is_elem ? _test.size() : _test_neighbor.size();
  const auto nrows = is_elem ? _count : _neighbor_count;

  // The residuals of all rows of the side are computed together and then distributed to the
  // neighbor variables
  DenseVector<Number> re(ntest * nrows);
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
      _assembly.saveLocalArrayResidual(re, _i, ntest, _work_vector);
    }
  }

  if (is_elem)
  {
    prepareVectorTag(_assembly, _var.number());
    _local_re += re;
    accumulateTaggedLocalResidual();
  }
  else
    for (const auto k : index_range(_neighbor_standard_vars))
    {
      prepareVectorTagNeighbor(_assembly, _neighbor_standard_vars[k]->number());
      for (const auto i : make_range(ntest))
        _local_re(i) += re(k * ntest + i);
      accumulateTaggedLocalResidual();
    }
}

void
ArrayToStandardInterfaceKernel::computeResidual()
{
  // Skip the side that has the interface variables on the wrong elements; see the comment in
  // InterfaceKernelTempl::computeResidual
  if (!_var.activeOnSubdomain(_current_elem->subdomain_id()) ||
      !neighborVariable().activeOnSubdomain(_neighbor_elem->subdomain_id()))
    return;

  stackNeighborValues();
  precalculateResidual();

  computeElemNeighResidual(Moose::Element);

  // This also prevents computing a residual if the neighbor variables are auxiliary
  if (_same_system)
    computeElemNeighResidual(Moose::Neighbor);
}

void
ArrayToStandardInterfaceKernel::computeElemNeighJacobianBlock(Moose::DGJacobianType type,
                                                              const MooseVariableFEBase & ivar,
                                                              const MooseVariableFEBase & jvar,
                                                              const bool interface_jvar)
{
  const bool elem_row = (type == Moose::ElementElement || type == Moose::ElementNeighbor);
  const bool elem_col = (type == Moose::ElementElement || type == Moose::NeighborElement);
  const auto ntest = elem_row ? _test.size() : _test_neighbor.size();
  const auto nphi = elem_col ? jvar.phiFaceSize() : jvar.phiFaceNeighborSize();

  if (type == Moose::ElementElement)
    prepareMatrixTag(_assembly, ivar.number(), jvar.number());
  else
    prepareMatrixTagNeighbor(_assembly, ivar.number(), jvar.number(), type);

  // Skip the computation if jvar does not live on the current side
  if (_local_ke.m() == 0 || _local_ke.n() == 0 || nphi == 0)
    return;

  // The qp blocks have all neighbor components as rows on the secondary side and as columns for a
  // neighbor jvar, of which the component of each standard variable is selected
  const auto ivar_index = elem_row ? libMesh::invalid_uint : neighborVariableIndex(ivar.number());
  const auto jvar_index = elem_col ? libMesh::invalid_uint : neighborVariableIndex(jvar.number());
  mooseAssert((ivar_index == libMesh::invalid_uint || ivar.sys().number() == _sys.number()) &&
                  (jvar_index == libMesh::invalid_uint || jvar.sys().number() == _sys.number()),
              "Should not try to assemble for another system at this time");

  for (_qp = 0; _qp < _qrule->n_points(); _qp++)
  {
    if (interface_jvar)
      initQpJacobian(type);
    else
      initQpOffDiagJacobian(type, jvar);
    for (_i = 0; _i < ntest; _i++)
      for (_j = 0; _j < nphi; _j++)
      {
        const RealEigenMatrix block = computeQpArrayOffDiagJacobian(type, jvar);
        _work_matrix = block.block(ivar_index == libMesh::invalid_uint ? 0 : ivar_index,
                                   jvar_index == libMesh::invalid_uint ? 0 : jvar_index,
                                   ivar_index == libMesh::invalid_uint ? block.rows() : 1,
                                   jvar_index == libMesh::invalid_uint ? block.cols() : 1) *
                       _JxW[_qp] * _coord[_qp];
        _assembly.saveFullLocalArrayJacobian(
            _local_ke, _i, ntest, _j, nphi, ivar.number(), jvar.number(), _work_matrix);
      }
  }

  accumulateTaggedLocalMatrix();
}

void
ArrayToStandardInterfaceKernel::computeElemNeighJacobian(Moose::DGJacobianType type)
{
  const bool elem_row = (type == Moose::ElementElement || type == Moose::ElementNeighbor);
  const bool elem_col = (type == Moose::ElementElement || type == Moose::NeighborElement);
  const std::vector<const MooseVariableFEBase *> primary = {&_var};
  const std::vector<const MooseVariableFEBase *> neighbors(_neighbor_standard_vars.begin(),
                                                           _neighbor_standard_vars.end());
  for (const auto * const ivar : elem_row ? primary : neighbors)
    for (const auto * const jvar : elem_col ? primary : neighbors)
      computeElemNeighJacobianBlock(type, *ivar, *jvar, true);
}

void
ArrayToStandardInterfaceKernel::computeOffDiagElemNeighJacobian(Moose::DGJacobianType type,
                                                                const MooseVariableFEBase & jvar)
{
  if (jvar.fieldType() == Moose::VarFieldType::VAR_FIELD_VECTOR)
    mooseError("Vector variable cannot be coupled into array interface kernel currently");

  const bool elem_row = (type == Moose::ElementElement || type == Moose::ElementNeighbor);
  if (elem_row)
    computeElemNeighJacobianBlock(type, _var, jvar, false);
  else
    for (const auto * const ivar : _neighbor_standard_vars)
      computeElemNeighJacobianBlock(type, *ivar, jvar, false);
}

RealEigenVector
ArrayToStandardInterfaceKernel::computeQpArrayJacobian(Moose::DGJacobianType type)
{
  const bool elem_row = (type == Moose::ElementElement || type == Moose::ElementNeighbor);
  return RealEigenVector::Zero(elem_row ? _count : _neighbor_count);
}

RealEigenMatrix
ArrayToStandardInterfaceKernel::computeQpArrayOffDiagJacobian(Moose::DGJacobianType type,
                                                              const MooseVariableFEBase & jvar)
{
  const bool elem_row = (type == Moose::ElementElement || type == Moose::ElementNeighbor);
  const bool elem_col = (type == Moose::ElementElement || type == Moose::NeighborElement);
  const bool neighbor_jvar = !elem_col && isNeighborVariable(_sys.number(), jvar.number());
  if ((type == Moose::ElementElement && jvar.number() == _var.number()) ||
      (type == Moose::NeighborNeighbor && neighbor_jvar))
    return computeQpArrayJacobian(type).asDiagonal();
  else
    return RealEigenMatrix::Zero(elem_row ? _count : _neighbor_count,
                                 neighbor_jvar ? _neighbor_count : jvar.count());
}

void
ArrayToStandardInterfaceKernel::computeJacobian()
{
  // See the comment in InterfaceKernelTempl::computeResidual
  if (!_var.activeOnSubdomain(_current_elem->subdomain_id()) ||
      !neighborVariable().activeOnSubdomain(_neighbor_elem->subdomain_id()))
    return;

  stackNeighborValues();
  precalculateJacobian();

  computeElemNeighJacobian(Moose::ElementElement);
  if (_same_system)
    computeElemNeighJacobian(Moose::NeighborNeighbor);
}

void
ArrayToStandardInterfaceKernel::computeElementOffDiagJacobian(const unsigned int jvar_num)
{
  // See the comment in InterfaceKernelTempl::computeResidual
  if (!_var.activeOnSubdomain(_current_elem->subdomain_id()) ||
      !neighborVariable().activeOnSubdomain(_neighbor_elem->subdomain_id()))
    return;

  stackNeighborValues();

  const auto & jvar = getVariable(jvar_num);
  if (jvar_num == _var.number())
  {
    precalculateJacobian();
    computeElemNeighJacobianBlock(Moose::ElementElement, _var, jvar, true);
  }
  else if (isNeighborVariable(_sys.number(), jvar_num))
  {
    if (_same_system)
    {
      precalculateJacobian();
      computeElemNeighJacobianBlock(Moose::ElementNeighbor, _var, jvar, true);
    }
  }
  else
  {
    precalculateOffDiagJacobian(jvar_num);
    computeOffDiagElemNeighJacobian(Moose::ElementElement, jvar);
    computeOffDiagElemNeighJacobian(Moose::ElementNeighbor, jvar);
  }
}

void
ArrayToStandardInterfaceKernel::computeNeighborOffDiagJacobian(const unsigned int jvar_num)
{
  for (const auto * const ivar : _neighbor_standard_vars)
    computeNeighborRowOffDiagJacobian(ivar->number(), jvar_num);
}

void
ArrayToStandardInterfaceKernel::computeNeighborRowOffDiagJacobian(const unsigned int ivar_num,
                                                                  const unsigned int jvar_num)
{
  // See the comment in InterfaceKernelTempl::computeResidual
  if (!_var.activeOnSubdomain(_current_elem->subdomain_id()) ||
      !neighborVariable().activeOnSubdomain(_neighbor_elem->subdomain_id()))
    return;

  // We don't care about any contribution to the neighbor Jacobian rows if it's not in the system
  // we are currently working with (the variable's system)
  if (!_same_system)
    return;

  stackNeighborValues();

  const auto & ivar = getVariable(ivar_num);
  const auto & jvar = getVariable(jvar_num);
  if (jvar_num == _var.number())
  {
    precalculateJacobian();
    computeElemNeighJacobianBlock(Moose::NeighborElement, ivar, jvar, true);
  }
  else if (isNeighborVariable(_sys.number(), jvar_num))
  {
    precalculateJacobian();
    computeElemNeighJacobianBlock(Moose::NeighborNeighbor, ivar, jvar, true);
  }
  else
  {
    if (jvar.fieldType() == Moose::VarFieldType::VAR_FIELD_VECTOR)
      mooseError("Vector variable cannot be coupled into array interface kernel currently");
    precalculateOffDiagJacobian(jvar_num);
    computeElemNeighJacobianBlock(Moose::NeighborElement, ivar, jvar, false);
    computeElemNeighJacobianBlock(Moose::NeighborNeighbor, ivar, jvar, false);
  }
}

void
ArrayToStandardInterfaceKernel::computeResidualAndJacobian()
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

    if (isNeighborVariable(_sys.number(), ivar))
      computeNeighborRowOffDiagJacobian(ivar, jvar);
  }
}
