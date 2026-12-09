//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMMatrixCoefficientFunction.h"
#include "MFEMProblem.h"
#include "MooseUtils.h"

registerMooseObject("MooseApp", MFEMMatrixCoefficientFunction);

InputParameters
MFEMMatrixCoefficientFunction::validParams()
{
  auto params = Function::validParams();
  params.addClassDescription(
      "Declares a named MFEM matrix coefficient assembled from scalar coefficient names and/or "
      "numeric literals, evaluated at position and time.");
  params.addRequiredParam<std::vector<std::vector<MFEMScalarCoefficientName>>>(
      "matrix",
      "Nonempty, square, matrix of scalar coefficient names or numeric literals. Semicolons "
      "separate rows and whitespace separates entries. Dimensions are inferred.");
  return params;
}

MFEMMatrixCoefficientFunction::MFEMMatrixCoefficientFunction(const InputParameters & parameters)
  : Function(parameters),
    _entries(getParam<std::vector<std::vector<MFEMScalarCoefficientName>>>("matrix")),
    _mfem_problem(getMFEMProblem())
{
  if (_entries.empty())
    paramError("matrix", "Must not be empty.");
  for (const auto & row : _entries)
    if (row.size() != _entries.size())
      paramError("matrix", "All rows must have ", _entries.size(), " entries");

  _mfem_problem.getCoefficients().declareMatrix<mfem::MatrixArrayCoefficient>(name(),
                                                                              _entries.size());
}

void
MFEMMatrixCoefficientFunction::initialSetup()
{
  auto & manager = _mfem_problem.getCoefficients();
  auto & matrix = cast_ref<mfem::MatrixArrayCoefficient &>(manager.getMatrixCoefficient(name()));
  for (const auto i : index_range(_entries))
    for (const auto j : index_range(_entries[i]))
      matrix.Set(i, j, &manager.getScalarCoefficient(_entries[i][j]), /*own=*/false);
}

MFEMProblem &
MFEMMatrixCoefficientFunction::getMFEMProblem() const
{
  auto * const problem =
      dynamic_cast<MFEMProblem *>(getCheckedPointerParam<SubProblem *>("_subproblem"));
  if (!problem)
    mooseError("MFEMMatrixCoefficientFunction requires an MFEMProblem.");
  return *problem;
}

#endif
