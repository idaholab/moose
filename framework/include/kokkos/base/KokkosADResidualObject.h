//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosADVariableValue.h"

#include <type_traits>

namespace Moose::Kokkos
{

/**
 * Setup of the AD accessors of a pointwise AD residual object. The accessors are created during
 * construction and register their requests here. During initial setup, once the coupling matrix
 * of the residual system is final, the setup builds one slot table per component of the residual
 * variable. In the table of a component, each request whose variable is a nonlinear variable of
 * the residual system coupled to that component receives a slot block, and every other request
 * carries no derivatives. An accessor of a variable with several components reads the component of
 * the residual variable.
 */
class ADSlotSetup
{
public:
  /**
   * Register an AD accessor
   * @param var The variable read by the accessor
   * @param gradient Whether the accessor reads the gradient
   * @returns The registration index, which the accessor keeps to find its slot in a slot table
   */
  unsigned int add(const Variable & var, bool gradient);

  /**
   * Assign the slots of all registered accessors, one slot table per component of the residual
   * variable
   * @param object The residual object, for error messages
   * @param ivar The Kokkos residual variable
   * @param max_slots The number of derivative slots declared by the residual object
   */
  void assign(const MooseObject & object, const Variable & ivar, unsigned int max_slots);

  /**
   * Get the slot tables of the components of the residual variable
   */
  const ADSlotTables & tables() const { return _tables; }

private:
  /// A registered accessor
  struct Request
  {
    /// Variable read by the accessor
    Variable var;
    /// Whether the accessor reads the gradient
    bool gradient;
  };

  /**
   * Whether a component of a variable carries derivatives for a component of the residual
   * variable: a nonlinear variable of the residual system at its current state that the coupling
   * matrix couples to the residual component
   * @param ivar The Kokkos residual variable
   * @param icomp The component of the residual variable
   * @param var The variable read by an accessor
   * @param comp The component of the variable read by the accessor
   */
  bool seeded(const Variable & ivar,
              unsigned int icomp,
              const Variable & var,
              unsigned int comp) const;

  /// Registered accessors
  std::vector<Request> _requests;
  /// Slot tables of the components of the residual variable
  ADSlotTables _tables;
};

} // namespace Moose::Kokkos
