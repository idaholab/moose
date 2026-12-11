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
  virtual void AddGlobalScalarKernel(std::shared_ptr<MFEMGlobalScalarKernel> kernel) override;
  virtual void
  AddGlobalScalarCouplingKernel(std::shared_ptr<MFEMGlobalScalarCouplingKernel> kernel) override;
  virtual void AddGlobalScalarCouplingBC(std::shared_ptr<MFEMGlobalScalarCouplingBC> bc) override;

  virtual bool IsTimeDependent() const override { return true; }

protected:
  virtual void BuildBilinearForms() override;
  virtual void BuildMixedBilinearForms() override;
  virtual void BuildNonlinearForms() override;
  virtual void BuildGlobalScalarForms() override;
  virtual void EliminateCoupledVariables() override;

  /// Timestep size
  mfem::real_t _dt;

  Moose::MFEM::NamedFieldsMap<Moose::MFEM::NamedFieldsMap<std::vector<std::shared_ptr<MFEMKernel>>>>
      _td_kernels_map;
  /// Containers to store contributions to weak form of the form (F du/dt, v)
  Moose::MFEM::NamedFieldsMap<mfem::ParBilinearForm> _td_blfs;
  Moose::MFEM::NamedFieldsMap<Moose::MFEM::NamedFieldsMap<mfem::ParMixedBilinearForm>>
      _td_mblfs; // named according to trial variable

  /// Global scalar kernels acting on time derivatives, named according to test variable and the
  /// time integral of the trial variable
  Moose::MFEM::NamedFieldsMap<
      Moose::MFEM::NamedFieldsMap<std::vector<std::shared_ptr<MFEMGlobalScalarKernel>>>>
      _td_global_scalar_kernels_map;
  /// Global scalar coupling kernels acting on time derivatives, named according to test variable
  /// and the time integral of the trial variable
  Moose::MFEM::NamedFieldsMap<
      Moose::MFEM::NamedFieldsMap<std::vector<std::shared_ptr<MFEMGlobalScalarCouplingKernel>>>>
      _td_global_scalar_coupling_kernels_map;
  /// Global scalar coupling boundary conditions acting on time derivatives, named according to test
  /// variable and the time integral of the trial variable
  Moose::MFEM::NamedFieldsMap<
      Moose::MFEM::NamedFieldsMap<std::vector<std::shared_ptr<MFEMGlobalScalarCouplingBC>>>>
      _td_global_scalar_coupling_bcs_map;

  /// Map between variable names and their time derivatives
  const Moose::MFEM::TimeDerivativeMap & _time_derivative_map;

private:
  /// Add a global scalar kernel, or a kernel or boundary condition coupling field and global scalar
  /// variables, to @p td_objects_map if its trial variable is a time derivative, and to
  /// @p objects_map otherwise
  template <typename T>
  void AddToGlobalScalarMaps(
      std::shared_ptr<T> object,
      Moose::MFEM::NamedFieldsMap<Moose::MFEM::NamedFieldsMap<std::vector<std::shared_ptr<T>>>> &
          objects_map,
      Moose::MFEM::NamedFieldsMap<Moose::MFEM::NamedFieldsMap<std::vector<std::shared_ptr<T>>>> &
          td_objects_map);

  friend class TimeDependentEquationSystemProblemOperator;
};

template <typename T>
void
TimeDependentEquationSystem::AddToGlobalScalarMaps(
    std::shared_ptr<T> object,
    Moose::MFEM::NamedFieldsMap<Moose::MFEM::NamedFieldsMap<std::vector<std::shared_ptr<T>>>> &
        objects_map,
    Moose::MFEM::NamedFieldsMap<Moose::MFEM::NamedFieldsMap<std::vector<std::shared_ptr<T>>>> &
        td_objects_map)
{
  const auto & trial_var_name = object->getTrialVariableName();
  if (_time_derivative_map.isTimeDerivative(trial_var_name))
    AddToGlobalScalarMap(td_objects_map,
                         _time_derivative_map.getTimeIntegralName(trial_var_name),
                         std::move(object));
  else
    AddToGlobalScalarMap(objects_map, trial_var_name, std::move(object));
}

} // namespace Moose::MFEM

#endif
