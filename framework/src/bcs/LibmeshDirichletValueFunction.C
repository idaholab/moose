//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "LibmeshDirichletValueFunction.h"
#include "ParallelUniqueId.h"

#include "libmesh/dense_vector.h"

LibmeshDirichletValueFunction::LibmeshDirichletValueFunction(
    const std::vector<std::shared_ptr<LibmeshDirichletBCBase>> & bcs)
  : _bcs(bcs)
{
  mooseAssert(!_bcs.empty(), "A boundary condition copy is required");
  this->_initialized = true;
  this->_is_time_dependent = !_bcs.front()->isConstant();
}

std::unique_ptr<libMesh::FunctionBase<Number>>
LibmeshDirichletValueFunction::clone() const
{
  return std::make_unique<LibmeshDirichletValueFunction>(_bcs);
}

Real
LibmeshDirichletValueFunction::value(const libMesh::Point & p, const Real time) const
{
  if (_bcs.size() >= libMesh::n_threads())
  {
    // libMesh evaluates this only inside its own threaded constraint loop. A thread there holds no
    // other ParallelUniqueId, so an id is always free for it.
    const ParallelUniqueId puid;
    return _bcs[puid.id]->prescribedValue(p, time);
  }

  // An application can run on fewer threads than libMesh's constraint loop uses. Then some threads
  // have no copy of their own, so all threads share the first copy, one at a time.
  static libMesh::Threads::spin_mutex shared_copy_mutex;
  libMesh::Threads::spin_mutex::scoped_lock lock(shared_copy_mutex);
  return _bcs.front()->prescribedValue(p, time);
}

Number
LibmeshDirichletValueFunction::operator()(const libMesh::Point & p, const Real time)
{
  return value(p, time);
}

void
LibmeshDirichletValueFunction::operator()(const libMesh::Point & p,
                                          const Real time,
                                          DenseVector<Number> & output)
{
  const auto v = value(p, time);
  for (const auto i : make_range(output.size()))
    output(i) = v;
}

Number
LibmeshDirichletValueFunction::component(unsigned int, const libMesh::Point & p, const Real time)
{
  return value(p, time);
}
