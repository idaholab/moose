//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "GlobalScalarEquations.h"
#include "MFEMGlobalScalarCoupling.h"
#include "MFEMGlobalScalarKernel.h"
#include "libmesh/int_range.h"
#include "libmesh/utility.h"

#include <algorithm>

namespace
{
bool
containsVarName(const std::vector<std::string> & names, const std::string & name)
{
  return std::find(names.begin(), names.end(), name) != names.end();
}

void
addVarNameIfMissing(std::vector<std::string> & names, const std::string & name)
{
  if (!containsVarName(names, name))
    names.push_back(name);
}

/// Build the matrix with a single column, that of a global scalar variable, whose entries are the
/// true-DoF vector @p column on @p fespace. Only the nonzero entries of @p column are stored.
std::unique_ptr<mfem::HypreParMatrix>
globalScalarColumnMatrix(const Moose::MFEM::GlobalScalarVariables & global_scalar_variables,
                         const mfem::ParFiniteElementSpace & fespace,
                         const mfem::Vector & column)
{
  const auto * const column_data = column.HostRead();
  std::vector<int> I(column.Size() + 1, 0);
  std::vector<HYPRE_BigInt> J;
  std::vector<mfem::real_t> data;
  for (const auto i : make_range(column.Size()))
  {
    if (column_data[i] != 0.0)
    {
      J.push_back(0);
      data.push_back(column_data[i]);
    }
    I[i + 1] = J.size();
  }
  const auto col_offsets = global_scalar_variables.GetTrueDofOffsets();
  return std::make_unique<mfem::HypreParMatrix>(fespace.GetComm(),
                                                column.Size(),
                                                fespace.GlobalTrueVSize(),
                                                1,
                                                I.data(),
                                                J.data(),
                                                data.data(),
                                                fespace.GetTrueDofOffsets(),
                                                col_offsets.data());
}

/// Build the 1x1 matrix with entry @p value, coupling two global scalar variables.
std::unique_ptr<mfem::HypreParMatrix>
globalScalarMatrix(const Moose::MFEM::GlobalScalarVariables & global_scalar_variables,
                   const mfem::real_t value)
{
  const auto num_rows = global_scalar_variables.TrueVSize();
  const int I[2] = {0, num_rows};
  const HYPRE_BigInt J[1] = {0};
  const auto offsets = global_scalar_variables.GetTrueDofOffsets();
  return std::make_unique<mfem::HypreParMatrix>(global_scalar_variables.GetComm(),
                                                num_rows,
                                                1,
                                                1,
                                                I,
                                                J,
                                                &value,
                                                offsets.data(),
                                                offsets.data());
}
}

namespace Moose::MFEM
{

bool
GlobalScalarEquations::ReplaceTimeDerivative(std::string & trial_var_name) const
{
  if (!_time_derivative_map || !_time_derivative_map->isTimeDerivative(trial_var_name))
    return false;
  trial_var_name = _time_derivative_map->getTimeIntegralName(trial_var_name);
  return true;
}

void
GlobalScalarEquations::AddKernel(std::shared_ptr<MFEMGlobalScalarKernel> kernel)
{
  std::string trial_var_name = kernel->getTrialVariableName();
  const bool is_time_derivative = ReplaceTimeDerivative(trial_var_name);
  _kernels.push_back({std::move(kernel), std::move(trial_var_name), is_time_derivative});
}

void
GlobalScalarEquations::AddCoupling(std::shared_ptr<MFEMGlobalScalarCoupling> coupling)
{
  coupling->checkLinearFormIsSet();
  std::string field_var_name = coupling->getFieldVariableName();
  std::string global_scalar_var_name = coupling->getGlobalScalarVariableName();
  const bool is_time_derivative = ReplaceTimeDerivative(
      coupling->isTestVariableGlobalScalar() ? field_var_name : global_scalar_var_name);
  _couplings.push_back({std::move(coupling),
                        std::move(field_var_name),
                        std::move(global_scalar_var_name),
                        is_time_derivative});
}

void
GlobalScalarEquations::Init(const GridFunctions & gridfunctions,
                            GlobalScalarVariables & global_scalar_variables,
                            const std::vector<std::string> & field_var_names)
{
  _gridfunctions = &gridfunctions;
  _global_scalar_variables = &global_scalar_variables;
  _field_var_names = field_var_names;

  // Global scalar variables on the left hand side of any equation, and field variables coupled to
  // global scalar variables
  std::vector<std::string> acted_on_var_names, coupled_field_var_names;
  for (const auto & [coupling, field_var_name, global_scalar_var_name, _] : _couplings)
  {
    addVarNameIfMissing(coupling->isTestVariableGlobalScalar() ? _global_scalar_var_names
                                                               : acted_on_var_names,
                        global_scalar_var_name);
    addVarNameIfMissing(coupled_field_var_names, field_var_name);
  }
  for (const auto & [kernel, trial_var_name, _] : _kernels)
  {
    addVarNameIfMissing(_global_scalar_var_names, kernel->getTestVariableName());
    if (kernel->getBilinearCoefficient())
      addVarNameIfMissing(acted_on_var_names, trial_var_name);
  }

  for (const auto & var_name : acted_on_var_names)
    if (!containsVarName(_global_scalar_var_names, var_name))
      mooseError("Kernels or boundary conditions act on MFEM global scalar variable '",
                 var_name,
                 "', but it has no equation in the equation system. Add a kernel or boundary "
                 "condition with '",
                 var_name,
                 "' as its test variable.");
  for (const auto & var_name : _global_scalar_var_names)
    if (!containsVarName(acted_on_var_names, var_name))
      mooseError("MFEM global scalar variable '",
                 var_name,
                 "' has an equation, but no kernel or boundary condition acts on it, so the system "
                 "would be singular. Add a kernel or boundary condition with '",
                 var_name,
                 "' (or its time derivative) as its trial variable.");
  for (const auto & var_name : coupled_field_var_names)
    if (!containsVarName(_field_var_names, var_name))
      mooseError("Kernels or boundary conditions couple MFEM field variable '",
                 var_name,
                 "' to a global scalar variable, but it is not a trial variable of the equation "
                 "system. Add a kernel acting on '",
                 var_name,
                 "'.");
}

void
GlobalScalarEquations::Build(NamedFieldsMap<mfem::ParLinearForm> & field_lfs, const mfem::real_t dt)
{
  _coefficients.clear();
  _rhs.clear();
  for (const auto & var_name : _global_scalar_var_names)
  {
    _coefficients[{var_name, var_name}] = 0.0;
    _rhs[var_name] = 0.0;
  }

  // The trial variables have not yet been updated, so still have their values at the previous
  // timestep, which terms involving time derivatives contribute to the right hand side
  for (const auto & [kernel, trial_var_name, is_time_derivative] : _kernels)
  {
    const auto & test_var_name = kernel->getTestVariableName();
    auto & rhs = _rhs[test_var_name];
    if (auto * const coefficient = kernel->getLinearCoefficient())
      rhs += dt * MFEMGlobalScalarKernel::coefficientValue(*coefficient);
    if (auto * const coefficient = kernel->getBilinearCoefficient())
    {
      const auto value = MFEMGlobalScalarKernel::coefficientValue(*coefficient);
      _coefficients[{test_var_name, trial_var_name}] += is_time_derivative ? value : dt * value;
      if (is_time_derivative)
        rhs += value * _global_scalar_variables->GetRef(trial_var_name)(0);
    }
  }

  _rows.clear();
  _columns.clear();
  for (const auto & [coupling, field_var_name, global_scalar_var_name, is_time_derivative] :
       _couplings)
  {
    const auto & field = _gridfunctions->GetRef(field_var_name);
    mfem::ParLinearForm lf(field.ParFESpace());
    coupling->addCouplingIntegrator(lf);
    lf.Assemble();

    const bool is_row = coupling->isTestVariableGlobalScalar();
    if (!is_time_derivative)
      lf *= dt;
    else if (is_row)
      _rhs[global_scalar_var_name] += lf(field);
    else
      // The linear forms of field variables are already assembled and scaled
      field_lfs.GetRef(field_var_name)
          .Add(_global_scalar_variables->GetRef(global_scalar_var_name)(0), lf);

    mfem::Vector true_lf(field.ParFESpace()->GetTrueVSize());
    lf.ParallelAssemble(true_lf);
    auto & total = (is_row ? _rows : _columns)[{global_scalar_var_name, field_var_name}];
    if (total.Size())
      total += true_lf;
    else
      total = std::move(true_lf);
  }
}

void
GlobalScalarEquations::FormBlocks(const std::vector<mfem::Array<int>> & ess_tdof_lists,
                                  mfem::Array2D<const mfem::HypreParMatrix *> & h_blocks,
                                  mfem::BlockVector & trueX,
                                  mfem::BlockVector & trueRHS) const
{
  const auto num_fields = _field_var_names.size();
  _global_scalar_variables->GetTrueDofs(_global_scalar_var_names, trueX, num_fields);

  for (const auto i : index_range(_global_scalar_var_names))
  {
    const auto & var_name = _global_scalar_var_names[i];
    auto & rhs = trueRHS.GetBlock(num_fields + i);
    if (_global_scalar_variables->TrueVSize())
      rhs.HostWrite()[0] = libmesh_map_find(_rhs, var_name);

    // Blocks coupling global scalar variables, present where kernels couple them. Presence depends
    // only on the kernels, never on coefficient values, as building a block is collective. The
    // diagonal block is always present, if only as an explicit zero, so that the sizes of the block
    // row and column are defined.
    for (const auto j : index_range(_global_scalar_var_names))
      if (const auto it = _coefficients.find({var_name, _global_scalar_var_names[j]});
          it != _coefficients.end())
        h_blocks(num_fields + i, num_fields + j) =
            globalScalarMatrix(*_global_scalar_variables, it->second).release();

    // Blocks coupling the global scalar variable and field variables
    for (const auto j : index_range(_field_var_names))
    {
      const auto & field_var_name = _field_var_names[j];
      const auto & fespace = *_gridfunctions->GetRef(field_var_name).ParFESpace();

      // Row: l(u) in the equation of the global scalar variable. Its entries at essentially
      // constrained true DoFs of the field are eliminated, moving their contributions to the right
      // hand side.
      if (const auto it = _rows.find({var_name, field_var_name}); it != _rows.end())
      {
        std::unique_ptr<mfem::HypreParMatrix> row_block(
            globalScalarColumnMatrix(*_global_scalar_variables, fespace, it->second)->Transpose());
        const std::unique_ptr<mfem::HypreParMatrix> eliminated(
            row_block->EliminateCols(ess_tdof_lists[j]));
        eliminated->Mult(-1.0, trueX.GetBlock(j), 1.0, rhs);
        h_blocks(num_fields + i, j) = row_block.release();
      }

      // Column: s l(v) in the equation of the field variable. Its entries at essentially
      // constrained true DoFs of the field are zeroed, as those rows are identities.
      if (const auto it = _columns.find({var_name, field_var_name}); it != _columns.end())
      {
        auto column_block =
            globalScalarColumnMatrix(*_global_scalar_variables, fespace, it->second);
        column_block->EliminateRows(ess_tdof_lists[j]);
        h_blocks(j, num_fields + i) = column_block.release();
      }
    }
  }
}

void
GlobalScalarEquations::SetVariablesFromTrueVector(const mfem::BlockVector & trueX) const
{
  _global_scalar_variables->SetFromTrueDofs(
      _global_scalar_var_names, trueX, _field_var_names.size());
}

} // namespace Moose::MFEM

#endif
