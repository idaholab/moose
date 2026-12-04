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
#include <unordered_map>

namespace Moose::Kokkos
{

/**
 * Setup of the AD accessors of a pointwise AD object. The accessors and the readers of AD material
 * properties are created during construction and register their requests here. During initial
 * setup, once the coupling matrix of the residual system is final, the setup builds one slot table
 * per component of the residual variable. In the table of a component, each request whose variable
 * is a nonlinear variable of the residual system coupled to that component receives a slot block,
 * and every other request carries no derivatives. The stored derivatives of a property map to the
 * slot blocks of the same quantities, shared with the accessors. An accessor of a variable with
 * several components reads the component of the residual variable. A material has no residual
 * variable and one slot table: each request whose variable is a nonlinear variable at its current
 * state receives a slot block, and its consumers drop the blocks their coupling excludes. A table
 * also receives the displacement slots when the object is posed on the current configuration, or
 * reads a property that depends on the displacements, and a displacement component is seeded for
 * it. Then every table receives the dual slots of the instantiation carrying the displacement
 * derivatives.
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
   * Register an AD material property read by the object, whose stored derivatives are mapped to
   * the slots of the object
   * @param inputs The slot blocks of the stored derivatives in each subdomain
   * @returns The registration index, which the reader keeps to find its slot map in a slot table
   */
  unsigned int
  addProperty(const std::unordered_map<SubdomainID, std::vector<ADSlotBlock>> & inputs);

  /**
   * Assign the slots of all registered accessors, one slot table per component of the residual
   * variable, for an object that reads no AD material properties
   * @param object The residual object, for error messages
   * @param ivar The Kokkos residual variable
   * @param max_slots The number of derivative slots declared by the residual object
   */
  void assign(const MooseObject & object, const Variable & ivar, unsigned int max_slots);
  /**
   * Assign the slots of all registered accessors and the slot maps of all registered AD material
   * properties, one slot table per component of the residual variable. Then assign the
   * displacement slots, of the current configuration or of the properties that depend on the
   * displacements, and the dual slots of the displaced instantiation.
   * @param object The residual object, for error messages
   * @param ivar The Kokkos residual variable
   * @param max_slots The number of derivative slots declared by the residual object, which the
   * accessors and the property inputs may occupy ahead of the displacement slots
   * @param max_displaced_slots The number of dual slots of the instantiation carrying the
   * displacement derivatives
   * @param displacements The displacement variable of the current configuration
   * @param mesh The Kokkos mesh, which numbers the subdomains of the slot maps
   */
  void assign(const MooseObject & object,
              const Variable & ivar,
              unsigned int max_slots,
              unsigned int max_displaced_slots,
              const Variable & displacements,
              const Mesh & mesh);
  /**
   * Assign the slots of all registered accessors of a material and the slot maps of the AD
   * material properties it reads, in one slot table. Then assign the displacement slots and the
   * dual slots of the displaced instantiation.
   * @param object The material, for error messages
   * @param max_slots The number of derivative slots declared by the material, which the accessors
   * and the property inputs may occupy ahead of the displacement slots
   * @param max_displaced_slots The number of dual slots of the instantiation carrying the
   * displacement derivatives
   * @param displacements The displacement variable of the current configuration
   * @param mesh The Kokkos mesh, which numbers the subdomains of the slot maps
   */
  void assign(const MooseObject & object,
              unsigned int max_slots,
              unsigned int max_displaced_slots,
              const Variable & displacements,
              const Mesh & mesh);

  /**
   * Get the slot tables of the components of the residual variable, or the slot table of a material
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
   * Assign the slots of all registered accessors and the slot maps of all registered properties
   * @param object The object, for error messages
   * @param ivar The Kokkos residual variable, or nullptr for a material
   * @param max_slots The number of derivative slots declared by the object
   * @param max_displaced_slots The number of dual slots of the instantiation carrying the
   * displacement derivatives
   * @param displacements The displacement variable of the current configuration
   * @param mesh The Kokkos mesh, or nullptr for an object that reads no AD material properties
   */
  void assignSlots(const MooseObject & object,
                   const Variable * ivar,
                   unsigned int max_slots,
                   unsigned int max_displaced_slots,
                   const Variable & displacements,
                   const Mesh * mesh);
  /**
   * Assign the dual slots of the instantiation carrying the displacement derivatives in the table
   * of a component, once its true slots are assigned
   * @param object The object, for error messages
   * @param icomp The component of the residual variable
   * @param max_displaced_slots The number of dual slots of the instantiation
   * @param displaced Whether the object is posed on the current configuration
   */
  void assignDualSlots(const MooseObject & object,
                       unsigned int icomp,
                       unsigned int max_displaced_slots,
                       bool displaced);

  /**
   * Whether a component of a variable carries derivatives for a component of the residual
   * variable: a nonlinear variable at its current state, which for a residual object must also
   * belong to the residual system and be coupled to the residual component by the coupling matrix
   * @param ivar The Kokkos residual variable, or nullptr for a material
   * @param icomp The component of the residual variable
   * @param var The variable read by an accessor
   * @param comp The component of the variable read by the accessor
   */
  bool seeded(const Variable * ivar,
              unsigned int icomp,
              const Variable & var,
              unsigned int comp) const;
  /**
   * Whether a nonlinear variable carries derivatives for a component of the residual variable: a
   * variable of the residual system that the coupling matrix couples to the residual component
   * @param ivar The Kokkos residual variable
   * @param icomp The component of the residual variable
   * @param sys The system number of the variable
   * @param var The variable number in its system
   */
  bool coupled(const Variable & ivar, unsigned int icomp, unsigned int sys, unsigned int var) const;

  /// Registered accessors
  std::vector<Request> _requests;
  /// Slot blocks of the stored derivatives in each subdomain of each registered AD material
  /// property, owned by its property record
  std::vector<const std::unordered_map<SubdomainID, std::vector<ADSlotBlock>> *>
      _property_requests;
  /// Slot tables of the components of the residual variable
  ADSlotTables _tables;
};

} // namespace Moose::Kokkos
