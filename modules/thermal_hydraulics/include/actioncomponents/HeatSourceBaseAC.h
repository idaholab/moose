//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ActionComponentConvergenceInterface.h"
#include "ActionComponent.h"
#include "NamingInterface.h"

class HeatStructureInterfaceAC;

/**
 * Base class for ActionComponents that apply a heat source in regions of a heat structure
 * ActionComponent, mirroring the classic HeatSourceBase.
 */
class HeatSourceBaseAC : public virtual ActionComponent,
                         public NamingInterface,
                         public NoNonlinearConvergenceAC
{
public:
  static InputParameters validParams();
  HeatSourceBaseAC(const InputParameters & params);

protected:
  /// The heat structure, looked up by name lazily so 'hs' may be declared after this component
  const HeatStructureInterfaceAC & hs() const;

  /// Errors if one of the regions does not exist in the heat structure
  void checkRegions() const;

  /// Names of the heat structure subdomains in the regions this source is applied to
  std::vector<SubdomainName> subdomains() const;
};
