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
#include "MFEMGlobalScalarVariableUtils.h"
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

void
addCouplingIntegrator(mfem::ParLinearForm & lf, MFEMGlobalScalarCouplingKernel & kernel)
{
  if (auto * const integ = kernel.createCouplingLFIntegrator())
    kernel.isSubdomainRestricted() ? lf.AddDomainIntegrator(integ, kernel.getSubdomainMarkers())
                                   : lf.AddDomainIntegrator(integ);
}

void
addCouplingIntegrator(mfem::ParLinearForm & lf, MFEMGlobalScalarCouplingBC & bc)
{
  if (auto * const integ = bc.createCouplingLFIntegrator())
    bc.isBoundaryRestricted() ? lf.AddBoundaryIntegrator(integ, bc.getBoundaryMarkers())
                              : lf.AddBoundaryIntegrator(integ);
}

/// The true-DoF vector of an assembled linear form, as a matrix with a single column
std::unique_ptr<mfem::HypreParMatrix>
couplingColumnMatrix(mfem::ParLinearForm & lf)
{
  const auto & fespace = *lf.ParFESpace();
  mfem::Vector column(fespace.GetTrueVSize());
  lf.ParallelAssemble(column);
  return Moose::MFEM::globalScalarColumnMatrix(fespace, column);
}
}

namespace Moose::MFEM
{

template <typename T>
GlobalScalarEquations::Term<T>
GlobalScalarEquations::MakeTerm(std::shared_ptr<T> object) const
{
  const std::string trial_var_name = object->getTrialVariableName();
  if (_time_derivative_map && _time_derivative_map->isTimeDerivative(trial_var_name))
    return {std::move(object), _time_derivative_map->getTimeIntegralName(trial_var_name), true};
  return {std::move(object), trial_var_name, false};
}

void
GlobalScalarEquations::AddKernel(std::shared_ptr<MFEMGlobalScalarKernel> kernel)
{
  _kernels.push_back(MakeTerm(std::move(kernel)));
}

void
GlobalScalarEquations::AddCouplingKernel(std::shared_ptr<MFEMGlobalScalarCouplingKernel> kernel)
{
  _coupling_kernels.push_back(MakeTerm(std::move(kernel)));
}

void
GlobalScalarEquations::AddCouplingBC(std::shared_ptr<MFEMGlobalScalarCouplingBC> bc)
{
  _coupling_bcs.push_back(MakeTerm(std::move(bc)));
}

void
GlobalScalarEquations::Init(const GridFunctions & gridfunctions,
                            GlobalScalarVariables & global_scalar_variables,
                            MPI_Comm comm,
                            const std::vector<std::string> & field_var_names)
{
  _gridfunctions = &gridfunctions;
  _global_scalar_variables = &global_scalar_variables;
  _comm = comm;
  _field_var_names = field_var_names;

  // Global scalar variables on the left hand side of any equation, and field variables coupled to
  // global scalar variables
  std::vector<std::string> acted_on_var_names, coupled_field_var_names;
  const auto add_coupled_var_names =
      [this, &acted_on_var_names, &coupled_field_var_names](const auto & terms)
  {
    for (const auto & term : terms)
    {
      const auto & test_var_name = term.object->getTestVariableName();
      if (term.object->isGlobalScalarTest())
      {
        addVarNameIfMissing(_var_names, test_var_name);
        addVarNameIfMissing(coupled_field_var_names, term.trial_var_name);
      }
      else
      {
        addVarNameIfMissing(coupled_field_var_names, test_var_name);
        addVarNameIfMissing(acted_on_var_names, term.trial_var_name);
      }
    }
  };
  add_coupled_var_names(_coupling_bcs);
  add_coupled_var_names(_coupling_kernels);
  for (const auto & [kernel, trial_var_name, _] : _kernels)
  {
    addVarNameIfMissing(_var_names, kernel->getTestVariableName());
    if (kernel->isBilinear())
      addVarNameIfMissing(acted_on_var_names, trial_var_name);
  }

  for (const auto & var_name : acted_on_var_names)
    if (!containsVarName(_var_names, var_name))
      mooseError("Kernels act on MFEM global scalar variable '",
                 var_name,
                 "', but it has no equation in the equation system. Add a kernel with '",
                 var_name,
                 "' as its test variable.");
  for (const auto & var_name : _var_names)
    if (!containsVarName(acted_on_var_names, var_name))
      mooseError("MFEM global scalar variable '",
                 var_name,
                 "' has an equation, but no kernel acts on it, so the system would be singular. "
                 "Add a kernel with '",
                 var_name,
                 "' (or its time derivative) as its trial variable.");
  for (const auto & var_name : coupled_field_var_names)
    if (!containsVarName(_field_var_names, var_name))
      mooseError("Kernels couple MFEM variable '",
                 var_name,
                 "' to a global scalar variable, but it is not a trial variable of the equation "
                 "system. Add a kernel acting on '",
                 var_name,
                 "'.");
}

GlobalScalarEquations::CouplingForms
GlobalScalarEquations::BuildCouplingForms(const bool is_time_derivative) const
{
  CouplingForms lfs;
  const auto add_integrators = [this, is_time_derivative, &lfs](const auto & terms)
  {
    for (const auto & term : terms)
      if (term.is_time_derivative == is_time_derivative)
      {
        const std::string & test_var_name = term.object->getTestVariableName();
        auto & lf = lfs[{test_var_name, term.trial_var_name}];
        if (!lf)
        {
          const auto & field_var_name =
              term.object->isGlobalScalarTest() ? term.trial_var_name : test_var_name;
          lf = std::make_unique<mfem::ParLinearForm>(
              _gridfunctions->GetRef(field_var_name).ParFESpace());
        }
        addCouplingIntegrator(*lf, *term.object);
      }
  };
  add_integrators(_coupling_kernels);
  add_integrators(_coupling_bcs);

  for (const auto & [_, lf] : lfs)
    lf->Assemble();
  return lfs;
}

void
GlobalScalarEquations::Build(NamedFieldsMap<mfem::ParLinearForm> & field_lfs, const mfem::real_t dt)
{
  _coefficients.clear();
  _rhs.clear();
  for (const auto & var_name : _var_names)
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
    rhs += dt * kernel->computeLinearValue();
    if (kernel->isBilinear())
    {
      const auto value = kernel->computeBilinearValue();
      _coefficients[{test_var_name, trial_var_name}] += is_time_derivative ? value : dt * value;
      if (is_time_derivative)
        rhs += value * _global_scalar_variables->GetRef(trial_var_name)(0);
    }
  }

  _coupling_lfs = BuildCouplingForms(/*is_time_derivative=*/false);
  for (const auto & [_, lf] : _coupling_lfs)
    *lf *= dt;

  auto time_derivative_lfs = BuildCouplingForms(/*is_time_derivative=*/true);
  for (auto & [var_names, lf] : time_derivative_lfs)
  {
    const auto & [test_var_name, trial_var_name] = var_names;
    if (_global_scalar_variables->Has(test_var_name))
      _rhs[test_var_name] += (*lf)(_gridfunctions->GetRef(trial_var_name));
    else
      // The linear forms of field variables are already assembled and scaled
      field_lfs.GetRef(test_var_name).Add(_global_scalar_variables->GetRef(trial_var_name)(0), *lf);

    if (auto & coupling_lf = _coupling_lfs[var_names])
      *coupling_lf += *lf;
    else
      coupling_lf = std::move(lf);
  }
}

void
GlobalScalarEquations::FormBlocks(const std::vector<mfem::Array<int>> & ess_tdof_lists,
                                  mfem::Array2D<const mfem::HypreParMatrix *> & h_blocks,
                                  mfem::BlockVector & trueX,
                                  mfem::BlockVector & trueRHS) const
{
  const auto num_fields = _field_var_names.size();
  globalScalarValuesToTrueVector(*_global_scalar_variables, _var_names, trueX, num_fields, _comm);

  for (const auto i : index_range(_var_names))
  {
    const auto & var_name = _var_names[i];
    auto & rhs = trueRHS.GetBlock(num_fields + i);
    if (globalScalarTrueVSize(_comm))
      rhs.HostWrite()[0] = libmesh_map_find(_rhs, var_name);

    // Blocks coupling global scalar variables, present where kernels couple them. Presence depends
    // only on the kernels, never on coefficient values, as building a block is collective. The
    // diagonal block is always present, if only as an explicit zero, so that the sizes of the block
    // row and column are defined.
    for (const auto j : index_range(_var_names))
      if (const auto it = _coefficients.find({var_name, _var_names[j]}); it != _coefficients.end())
        h_blocks(num_fields + i, num_fields + j) = globalScalarMatrix(_comm, it->second).release();

    // Blocks coupling the global scalar variable and field variables
    for (const auto j : index_range(_field_var_names))
    {
      const auto & field_var_name = _field_var_names[j];

      // Row: l(u) in the equation of the global scalar variable. Its entries at essentially
      // constrained true DoFs of the field are eliminated, moving their contributions to the right
      // hand side.
      if (const auto it = _coupling_lfs.find({var_name, field_var_name}); it != _coupling_lfs.end())
      {
        std::unique_ptr<mfem::HypreParMatrix> row_block(
            couplingColumnMatrix(*it->second)->Transpose());
        const std::unique_ptr<mfem::HypreParMatrix> eliminated(
            row_block->EliminateCols(ess_tdof_lists[j]));
        eliminated->Mult(-1.0, trueX.GetBlock(j), 1.0, rhs);
        h_blocks(num_fields + i, j) = row_block.release();
      }

      // Column: s l(v) in the equation of the field variable. Its entries at essentially
      // constrained true DoFs of the field are zeroed, as those rows are identities.
      if (const auto it = _coupling_lfs.find({field_var_name, var_name}); it != _coupling_lfs.end())
      {
        auto column_block = couplingColumnMatrix(*it->second);
        column_block->EliminateRows(ess_tdof_lists[j]);
        h_blocks(j, num_fields + i) = column_block.release();
      }
    }
  }
}

void
GlobalScalarEquations::SetVariablesFromTrueVector(const mfem::BlockVector & trueX) const
{
  globalScalarValuesFromTrueVector(
      trueX, _field_var_names.size(), _var_names, *_global_scalar_variables, _comm);
}

} // namespace Moose::MFEM

#endif
