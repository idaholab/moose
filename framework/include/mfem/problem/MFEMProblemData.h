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
#include "ComplexEquationSystem.h"
#include "MFEMContainers.h"
#include "GlobalScalarVariables.h"
#include "CoefficientManager.h"
#include "MFEMLinearSolverBase.h"
#include "MFEMNonlinearSolverBase.h"
#include "MFEMRefinementMarker.h"

/// Base problem data struct.
struct MFEMProblemData
{
public:
  MFEMProblemData() = default;
  virtual ~MFEMProblemData() { ode_solver.reset(); };

  std::shared_ptr<mfem::ParMesh> pmesh{nullptr};
  Moose::MFEM::SubMeshes submeshes;
  Moose::MFEM::CoefficientManager coefficients;

  std::unique_ptr<mfem::ODESolver> ode_solver{nullptr};
  std::shared_ptr<Moose::MFEM::NonlinearSolverBase> nonlinear_solver{nullptr};
  std::shared_ptr<Moose::MFEM::LinearSolverBase> jacobian_solver{nullptr};

  Moose::MFEM::FECollections fecs;
  Moose::MFEM::FESpaces fespaces;
  Moose::MFEM::FESpaceHierarchies fespace_hierarchies;
  Moose::MFEM::GridFunctions gridfunctions;
  Moose::MFEM::TimeDerivativeMap time_derivative_map;
  Moose::MFEM::ComplexGridFunctions cmplx_gridfunctions;
  Moose::MFEM::GlobalScalarVariables global_scalar_variables;
  Moose::MFEM::Kernels kernels;
  Moose::MFEM::GlobalScalarKernels global_scalar_kernels;
  Moose::MFEM::BoundaryConditions bcs;
  Moose::MFEM::Constraints constraints;
  Moose::MFEM::EquationSystems eqn_systems;

  std::string mode_separator{"_"};

  std::shared_ptr<MFEMRefinementMarker> refiner;

  MPI_Comm comm;
  int myid;
  int num_procs;
};

#endif
