//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#pragma once

#include "EquationSystem.h"

namespace Moose::MFEM
{
/**
 * Class to store weak form components for time dependent PDEs
 */
class TimeDependentEquationSystem : public EquationSystem
{
public:
  TimeDependentEquationSystem(const Moose::MFEM::TimeDerivativeMap & time_derivative_map);

  virtual void SetTimeStep(mfem::real_t & dt) { _dt = dt; };
  virtual void AddKernel(std::shared_ptr<MFEMKernel> kernel) override;
  virtual void AddScalarKernel(std::shared_ptr<MFEMScalarKernel> kernel) override;
  virtual void AddScalarCouplingKernel(std::shared_ptr<MFEMScalarCouplingKernel> kernel) override;

  virtual bool IsTimeDependent() const override { return true; }

protected:
  virtual void BuildBilinearForms() override;
  virtual void BuildMixedBilinearForms() override;
  virtual void BuildNonlinearForms() override;
  virtual void BuildScalarForms() override;
  virtual void EliminateCoupledVariables() override;

  /// Timestep size
  mfem::real_t _dt;

  Moose::MFEM::NamedFieldsMap<Moose::MFEM::NamedFieldsMap<std::vector<std::shared_ptr<MFEMKernel>>>>
      _td_kernels_map;
  /// Containers to store contributions to weak form of the form (F du/dt, v)
  Moose::MFEM::NamedFieldsMap<mfem::ParBilinearForm> _td_blfs;
  Moose::MFEM::NamedFieldsMap<Moose::MFEM::NamedFieldsMap<mfem::ParMixedBilinearForm>>
      _td_mblfs; // named according to trial variable

  /// Scalar kernels acting on time derivatives, named according to test variable and the time
  /// integral of the trial variable
  Moose::MFEM::NamedFieldsMap<
      Moose::MFEM::NamedFieldsMap<std::vector<std::shared_ptr<MFEMScalarKernel>>>>
      _td_scalar_kernels_map;
  /// Scalar coupling kernels acting on time derivatives, named according to test variable and the
  /// time integral of the trial variable
  Moose::MFEM::NamedFieldsMap<
      Moose::MFEM::NamedFieldsMap<std::vector<std::shared_ptr<MFEMScalarCouplingKernel>>>>
      _td_scalar_coupling_kernels_map;

  /// Map between variable names and their time derivatives
  const Moose::MFEM::TimeDerivativeMap & _time_derivative_map;

private:
  /// Add a scalar or scalar coupling kernel to @p td_kernels_map if its trial variable is a time
  /// derivative, and to @p kernels_map otherwise
  template <typename T>
  void AddScalarKernelToMaps(
      std::shared_ptr<T> kernel,
      Moose::MFEM::NamedFieldsMap<Moose::MFEM::NamedFieldsMap<std::vector<std::shared_ptr<T>>>> &
          kernels_map,
      Moose::MFEM::NamedFieldsMap<Moose::MFEM::NamedFieldsMap<std::vector<std::shared_ptr<T>>>> &
          td_kernels_map);

  friend class TimeDependentEquationSystemProblemOperator;
};

template <typename T>
void
TimeDependentEquationSystem::AddScalarKernelToMaps(
    std::shared_ptr<T> kernel,
    Moose::MFEM::NamedFieldsMap<Moose::MFEM::NamedFieldsMap<std::vector<std::shared_ptr<T>>>> &
        kernels_map,
    Moose::MFEM::NamedFieldsMap<Moose::MFEM::NamedFieldsMap<std::vector<std::shared_ptr<T>>>> &
        td_kernels_map)
{
  const auto & trial_var_name = kernel->getTrialVariableName();
  if (_time_derivative_map.isTimeDerivative(trial_var_name))
    AddScalarKernelToMap(td_kernels_map,
                         _time_derivative_map.getTimeIntegralName(trial_var_name),
                         std::move(kernel));
  else
    AddScalarKernelToMap(kernels_map, trial_var_name, std::move(kernel));
}

} // namespace Moose::MFEM

#endif
