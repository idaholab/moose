//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ComputeResidualFunctor.h"
#include "FEProblemBase.h"

ComputeResidualFunctor::ComputeResidualFunctor(FEProblemBase & fe_problem)
  : _fe_problem(fe_problem), _jacobian_checks(false), _checking_jacobian(false)
{
}

void
ComputeResidualFunctor::setJacobianChecks(const bool requested)
{
  _jacobian_checks = requested;
  _checking_jacobian = false;
}

void
ComputeResidualFunctor::residual(const NumericVector<Number> & soln,
                                 NumericVector<Number> & residual,
                                 libMesh::NonlinearImplicitSystem & sys)
{
  libmesh_parallel_only(soln.comm());

  if (!_fe_problem.getFailNextNonlinearConvergenceCheck())
  {
    _fe_problem.computingNonlinearResid(!_checking_jacobian);
    _fe_problem.computeResidualSys(sys, soln, residual);
    _fe_problem.computingNonlinearResid(false);
  }
}
