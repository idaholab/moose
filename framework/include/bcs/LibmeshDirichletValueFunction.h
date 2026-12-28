//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "LibmeshDirichletBCBase.h"

#include "libmesh/function_base.h"

/**
 * Adapts a LibmeshDirichletBCBase's prescribed value to libMesh's FunctionBase interface, so that
 * libMesh's own Dirichlet constraint machinery can source the boundary data it projects from a
 * MOOSE boundary condition.
 *
 * libMesh evaluates one DirichletBoundary on every thread of its threaded constraint loop. A MOOSE
 * object such as a Function is not safe to evaluate concurrently. So this function holds one copy
 * of the boundary condition per thread, and it evaluates the copy of the calling thread.
 */
class LibmeshDirichletValueFunction : public libMesh::FunctionBase<Number>
{
public:
  /**
   * Constructor
   * @param bcs The thread copies of the boundary condition, indexed by thread. This function and
   * its clones refer to the vector, so the vector must stay at its address while a
   * libMesh::DirichletBoundary holds one of them.
   */
  LibmeshDirichletValueFunction(const std::vector<std::shared_ptr<LibmeshDirichletBCBase>> & bcs);

  virtual std::unique_ptr<libMesh::FunctionBase<Number>> clone() const override;

  virtual Number operator()(const libMesh::Point & p, const Real time = 0) override;

  virtual void
  operator()(const libMesh::Point & p, const Real time, DenseVector<Number> & output) override;

  /**
   * Evaluate the prescribed value
   * @param i The number of the variable in the system. This function serves one variable, so it
   * ignores \p i.
   */
  virtual Number component(unsigned int i, const libMesh::Point & p, Real time = 0) override;

private:
  /// Evaluate the copy of the boundary condition that belongs to the calling thread
  Real value(const libMesh::Point & p, Real time) const;

  /// The thread copies of the boundary condition that this function evaluates, indexed by thread
  const std::vector<std::shared_ptr<LibmeshDirichletBCBase>> & _bcs;
};
