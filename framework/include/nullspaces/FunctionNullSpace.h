//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "NullSpace.h"

class Function;

/**
 * One mode whose value on each variable is a function of position, evaluated at time zero
 */
class FunctionNullSpace : public NullSpace
{
public:
  static InputParameters validParams();

  FunctionNullSpace(const InputParameters & parameters);

  virtual unsigned int numModes() const override { return 1; }

  virtual Real
  value(unsigned int mode, unsigned int i, const Point & p, const THREAD_ID tid) const override;

private:
  /// The function of each variable, indexed by thread and then by variable. Projections run
  /// threaded, and a parsed function evaluates only on its own thread.
  std::vector<std::vector<const Function *>> _functions;
};
