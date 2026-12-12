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

namespace
{
// Face shape and test functions on the neighbor of a standard or an array variable, which are
// both of Real type
const ArrayVariablePhiValue &
neighborPhi(Assembly & assembly, const MooseVariableFEBase & var)
{
  if (const auto * const avar = dynamic_cast<const ArrayMooseVariable *>(&var))
    return assembly.phiFaceNeighbor(*avar);
  return assembly.phiFaceNeighbor(static_cast<const MooseVariable &>(var));
}

const ArrayVariablePhiGradient &
neighborGradPhi(Assembly & assembly, const MooseVariableFEBase & var)
{
  if (const auto * const avar = dynamic_cast<const ArrayMooseVariable *>(&var))
    return assembly.gradPhiFaceNeighbor(*avar);
  return assembly.gradPhiFaceNeighbor(static_cast<const MooseVariable &>(var));
}

const ArrayVariableTestValue &
neighborTest(const MooseVariableFEBase & var)
{
  if (const auto * const avar = dynamic_cast<const ArrayMooseVariable *>(&var))
    return avar->phiFaceNeighbor();
  return static_cast<const MooseVariable &>(var).phiFaceNeighbor();
}

const ArrayVariableTestGradient &
neighborGradTest(const MooseVariableFEBase & var)
{
  if (const auto * const avar = dynamic_cast<const ArrayMooseVariable *>(&var))
    return avar->gradPhiFaceNeighbor();
  return static_cast<const MooseVariable &>(var).gradPhiFaceNeighbor();
}
}

InputParameters
ArrayInterfaceKernel::validParams()
{
  InputParameters params = InterfaceKernelBase::validParams();
  params.registerBase("ArrayInterfaceKernel");
  params.addClassDescription("Base class for interface kernels with an array variable on the "
                             "primary side and either an array variable or one or more standard "
                             "variables on the secondary side.");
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
    _neighbor_vars(getNeighborVariables()),
    _neighbor_array_var(dynamic_cast<const ArrayMooseVariable *>(_neighbor_vars[0])),
    _neighbor_count(_neighbor_array_var ? _neighbor_array_var->count() : _neighbor_vars.size()),
    _neighbor_value(_neighbor_array_var ? (_is_implicit ? _neighbor_array_var->slnNeighbor()
                                                        : _neighbor_array_var->slnOldNeighbor())
                                        : _stacked_neighbor_value),
    _grad_neighbor_value(_neighbor_array_var
                             ? (_is_implicit ? _neighbor_array_var->gradSlnNeighbor()
                                             : _neighbor_array_var->gradSlnOldNeighbor())
                             : _stacked_grad_neighbor_value),
    // Array and standard variables share the Real shape functions, so the shape functions of the
    // first neighbor variable serve all neighbor variables
    _phi_neighbor(neighborPhi(_assembly, *_neighbor_vars[0])),
    _grad_phi_neighbor(neighborGradPhi(_assembly, *_neighbor_vars[0])),
    _test_neighbor(neighborTest(*_neighbor_vars[0])),
    _grad_test_neighbor(neighborGradTest(*_neighbor_vars[0])),
    _same_system(_var.sys().number() == _neighbor_vars[0]->sys().number()),
    _count(_var.count())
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

  if (!_neighbor_array_var)
    for (const auto * const var : _neighbor_vars)
    {
      const auto & svar = static_cast<const MooseVariable &>(*var);
      _standard_neighbor_values.push_back(_is_implicit ? &svar.slnNeighbor()
                                                       : &svar.slnOldNeighbor());
      _standard_grad_neighbor_values.push_back(_is_implicit ? &svar.gradSlnNeighbor()
                                                            : &svar.gradSlnOldNeighbor());
    }
}

std::vector<const MooseVariableFEBase *>
ArrayInterfaceKernel::getNeighborVariables()
{
  const auto n = coupledComponents("neighbor_var");
  std::vector<const MooseVariableFEBase *> vars;
  for (const auto i : make_range(n))
  {
    const auto * const var = getFieldVar("neighbor_var", i);
    if (!var)
      paramError("neighbor_var", "The neighbor variables must be finite element variables");
    vars.push_back(dynamic_cast<const MooseVariableFEBase *>(var));
  }

  const auto * const first = vars[0];
  if (first->fieldType() == Moose::VarFieldType::VAR_FIELD_ARRAY)
  {
    if (n > 1)
      paramError("neighbor_var",
                 "Only a single array variable or one or more standard variables can be "
                 "given as the neighbor variables");
  }
  else
    for (const auto * const var : vars)
    {
      if (var->fieldType() != Moose::VarFieldType::VAR_FIELD_STANDARD)
        paramError("neighbor_var",
                   "Only a single array variable or one or more standard variables can be "
                   "given as the neighbor variables");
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

void
ArrayInterfaceKernel::stackNeighborValues()
{
  if (_neighbor_array_var)
    return;

  const auto nqp = _qrule->n_points();
  _stacked_neighbor_value.resize(nqp);
  _stacked_grad_neighbor_value.resize(nqp);
  for (const auto qp : make_range(nqp))
  {
    _stacked_neighbor_value[qp].resize(_neighbor_count);
    _stacked_grad_neighbor_value[qp].resize(_neighbor_count, LIBMESH_DIM);
    for (const auto k : index_range(_standard_neighbor_values))
    {
      _stacked_neighbor_value[qp](k) = (*_standard_neighbor_values[k])[qp];
      for (const auto d : make_range(LIBMESH_DIM))
        _stacked_grad_neighbor_value[qp](k, d) = (*_standard_grad_neighbor_values[k])[qp](d);
    }
  }
}

bool
ArrayInterfaceKernel::isNeighborVariable(const unsigned int var_num) const
{
  return neighborVariableIndex(var_num) >= 0;
}

int
ArrayInterfaceKernel::neighborVariableIndex(const unsigned int var_num) const
{
  for (const auto k : index_range(_neighbor_vars))
    if (_neighbor_vars[k]->number() == var_num)
      return k;
  return -1;
}

void
ArrayInterfaceKernel::computeElemNeighResidual(Moose::DGResidualType type)
{
  const bool is_elem = (type == Moose::Element);
  const ArrayVariableTestValue & test_space = is_elem ? _test : _test_neighbor;
  const auto ntest = test_space.size();
  const auto nrows = is_elem ? _count : _neighbor_count;

  // Residuals of the qp loop are stored with all rows of the side, which are then distributed to
  // the neighbor variables when they are standard variables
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

  if (is_elem || _neighbor_array_var)
  {
    if (is_elem)
      prepareVectorTag(_assembly, _var.number());
    else
      prepareVectorTagNeighbor(_assembly, _neighbor_array_var->number());
    _local_re += re;
    accumulateTaggedLocalResidual();
  }
  else
    for (const auto k : index_range(_neighbor_vars))
    {
      prepareVectorTagNeighbor(_assembly, _neighbor_vars[k]->number());
      for (const auto i : make_range(ntest))
        _local_re(i) += re(k * ntest + i);
      accumulateTaggedLocalResidual();
    }
}

void
ArrayInterfaceKernel::computeResidual()
{
  // Skip the side that has the interface variables on the wrong elements; see the comment in
  // InterfaceKernelTempl::computeResidual
  if (!_var.activeOnSubdomain(_current_elem->subdomain_id()) ||
      !neighborVariable().activeOnSubdomain(_neighbor_elem->subdomain_id()))
    return;

  stackNeighborValues();
  precalculateResidual();

  computeElemNeighResidual(Moose::Element);

  // This also prevents computing a residual if the neighbor variable is auxiliary
  if (_same_system)
    computeElemNeighResidual(Moose::Neighbor);
}

void
ArrayInterfaceKernel::computeElemNeighJacobianBlock(Moose::DGJacobianType type,
                                                    const MooseVariableFEBase & ivar,
                                                    const MooseVariableFEBase & jvar,
                                                    const bool interface_jvar)
{
  const bool elem_row = (type == Moose::ElementElement || type == Moose::ElementNeighbor);
  const bool elem_col = (type == Moose::ElementElement || type == Moose::NeighborElement);
  const auto & test_space = elem_row ? _test : _test_neighbor;
  const auto ntest = test_space.size();
  const auto nphi = elem_col ? jvar.phiFaceSize() : jvar.phiFaceNeighborSize();

  if (type == Moose::ElementElement)
    prepareMatrixTag(_assembly, ivar.number(), jvar.number());
  else
    prepareMatrixTagNeighbor(_assembly, ivar.number(), jvar.number(), type);

  // Skip the computation if jvar does not live on the current side
  if (_local_ke.m() == 0 || _local_ke.n() == 0 || nphi == 0)
    return;

  // Rows of the qp block that belong to ivar: all rows for the primary variable or an array
  // neighbor, and the row of the component of a standard neighbor variable otherwise
  const int ivar_index = elem_row ? -1 : neighborVariableIndex(ivar.number());
  const bool row_slice = !elem_row && !_neighbor_array_var;
  // Columns of the qp block that belong to jvar, sliced the same way for a standard neighbor
  const int jvar_index = neighborVariableIndex(jvar.number());
  const bool col_slice = jvar_index >= 0 && !_neighbor_array_var;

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
        if (row_slice || col_slice)
        {
          const RealEigenMatrix block = _work_matrix.block(row_slice ? ivar_index : 0,
                                                           col_slice ? jvar_index : 0,
                                                           row_slice ? 1 : _work_matrix.rows(),
                                                           col_slice ? 1 : _work_matrix.cols());
          _work_matrix = block;
        }
        _assembly.saveFullLocalArrayJacobian(
            _local_ke, _i, ntest, _j, nphi, ivar.number(), jvar.number(), _work_matrix);
      }
  }

  accumulateTaggedLocalMatrix();
}

void
ArrayInterfaceKernel::computeElemNeighJacobian(Moose::DGJacobianType type)
{
  const bool elem_row = (type == Moose::ElementElement || type == Moose::ElementNeighbor);
  const bool elem_col = (type == Moose::ElementElement || type == Moose::NeighborElement);
  if (elem_row)
  {
    if (elem_col)
      computeElemNeighJacobianBlock(type, _var, _var, true);
    else
      for (const auto * const jvar : _neighbor_vars)
        computeElemNeighJacobianBlock(type, _var, *jvar, true);
  }
  else
    for (const auto * const ivar : _neighbor_vars)
    {
      if (elem_col)
        computeElemNeighJacobianBlock(type, *ivar, _var, true);
      else
        for (const auto * const jvar : _neighbor_vars)
          computeElemNeighJacobianBlock(type, *ivar, *jvar, true);
    }
}

void
ArrayInterfaceKernel::computeOffDiagElemNeighJacobian(Moose::DGJacobianType type,
                                                      const MooseVariableFEBase & jvar)
{
  if (jvar.fieldType() == Moose::VarFieldType::VAR_FIELD_VECTOR)
    mooseError("Vector variable cannot be coupled into array interface kernel currently");

  const bool elem_row = (type == Moose::ElementElement || type == Moose::ElementNeighbor);
  if (elem_row)
    computeElemNeighJacobianBlock(type, _var, jvar, false);
  else
    for (const auto * const ivar : _neighbor_vars)
      computeElemNeighJacobianBlock(type, *ivar, jvar, false);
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
  const unsigned int nrows = elem_row ? _count : _neighbor_count;
  if ((type == Moose::ElementElement && jvar.number() == _var.number()) ||
      (type == Moose::NeighborNeighbor && isNeighborVariable(jvar.number())))
    return computeQpArrayJacobian(type).asDiagonal();
  else
    return RealEigenMatrix::Zero(
        nrows, isNeighborVariable(jvar.number()) ? _neighbor_count : jvar.count());
}

void
ArrayInterfaceKernel::computeJacobian()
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
ArrayInterfaceKernel::computeElementOffDiagJacobian(const unsigned int jvar_num)
{
  // See the comment in InterfaceKernelTempl::computeResidual
  if (!_var.activeOnSubdomain(_current_elem->subdomain_id()) ||
      !neighborVariable().activeOnSubdomain(_neighbor_elem->subdomain_id()))
    return;

  stackNeighborValues();

  if (jvar_num == _var.number())
  {
    precalculateJacobian();
    computeElemNeighJacobianBlock(Moose::ElementElement, _var, _var, true);
  }
  else if (isNeighborVariable(jvar_num))
  {
    if (_same_system)
    {
      precalculateJacobian();
      computeElemNeighJacobianBlock(Moose::ElementNeighbor, _var, getVariable(jvar_num), true);
    }
  }
  else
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
  for (const auto * const ivar : _neighbor_vars)
    computeNeighborRowOffDiagJacobian(ivar->number(), jvar_num);
}

void
ArrayInterfaceKernel::computeNeighborRowOffDiagJacobian(const unsigned int ivar_num,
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
  else if (isNeighborVariable(jvar_num))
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

    if (_same_system && isNeighborVariable(ivar))
      computeNeighborRowOffDiagJacobian(ivar, jvar);
  }
}
