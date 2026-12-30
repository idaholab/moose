//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosTypes.h"

#include "MooseTypes.h"
#include "MooseVariableFieldBase.h"
#include "MooseVariableScalar.h"
#include "MoosePassKey.h"

class Coupleable;
class ScalarCoupleable;

namespace Moose::Kokkos
{

/**
 * The Kokkos variable object that carries the coupled variable and tag information
 */
class Variable
{
public:
  using CoupleableKey = ::Moose::PassKey<::Coupleable>;
  using ScalarCoupleableKey = ::Moose::PassKey<::ScalarCoupleable>;

  /**
   * Default constructor
   */
  Variable() = default;
  /**
   * Constructor
   * Initialize the variable with a MOOSE variable and vector tag ID
   * @param variable The MOOSE variable
   * @param tag The vector tag ID
   */
  Variable(const MooseVariableBase & variable, const TagID tag) { init(variable, tag); }
  /**
   * Constructor
   * Initialize the variable with a MOOSE variable and vector tag name
   * @param variable The MOOSE variable
   * @param tag_name The vector tag name
   */
  Variable(const MooseVariableBase & variable, const TagName & tag_name = Moose::SOLUTION_TAG)
  {
    init(variable, tag_name);
  }
  /**
   * Constructor
   * Initialize the variable with multiple MOOSE variables and vector tag ID
   * @param variables The MOOSE variables
   * @param tag The vector tag ID
   */
  ///@{
  Variable(const std::vector<const MooseVariableBase *> & variables, const TagID tag)
  {
    init(variables, tag);
  }
  Variable(const std::vector<MooseVariableBase *> & variables, const TagID tag)
  {
    init(variables, tag);
  }
  Variable(const std::vector<const MooseVariableFieldBase *> & variables, const TagID tag)
  {
    init(variables, tag);
  }
  Variable(const std::vector<MooseVariableFieldBase *> & variables, const TagID tag)
  {
    init(variables, tag);
  }
  Variable(const std::vector<const MooseVariableScalar *> & variables, const TagID tag)
  {
    init(variables, tag);
  }
  Variable(const std::vector<MooseVariableScalar *> & variables, const TagID tag)
  {
    init(variables, tag);
  }
  ///@}
  /**
   * Constructor
   * Initialize the variable with multiple MOOSE variables and vector tag name
   * @param variables The MOOSE variables
   * @param tag The vector tag ID
   */
  ///@{
  Variable(const std::vector<const MooseVariableBase *> & variables,
           const TagName & tag_name = Moose::SOLUTION_TAG)
  {
    init(variables, tag_name);
  }
  Variable(const std::vector<MooseVariableBase *> & variables,
           const TagName & tag_name = Moose::SOLUTION_TAG)
  {
    init(variables, tag_name);
  }
  Variable(const std::vector<const MooseVariableFieldBase *> & variables,
           const TagName & tag_name = Moose::SOLUTION_TAG)
  {
    init(variables, tag_name);
  }
  Variable(const std::vector<MooseVariableFieldBase *> & variables,
           const TagName & tag_name = Moose::SOLUTION_TAG)
  {
    init(variables, tag_name);
  }
  Variable(const std::vector<const MooseVariableScalar *> & variables,
           const TagName & tag_name = Moose::SOLUTION_TAG)
  {
    init(variables, tag_name);
  }
  Variable(const std::vector<MooseVariableScalar *> & variables,
           const TagName & tag_name = Moose::SOLUTION_TAG)
  {
    init(variables, tag_name);
  }
  ///@}
  /**
   * Initialize the variable with a MOOSE variable and vector tag ID
   * @param variable The MOOSE variable
   * @param tag The vector tag ID
   */
  void init(const MooseVariableBase & variable, const TagID tag);
  /**
   * Initialize the variable with a MOOSE variable and vector tag name
   * @param variable The MOOSE variable
   * @param tag_name The vector tag name
   */
  void init(const MooseVariableBase & variable, const TagName & tag_name = Moose::SOLUTION_TAG);
  /**
   * Initialize the variable with multiple MOOSE variables and vector tag ID
   * @param variables The MOOSE variables
   * @param tag The vector tag ID
   */
  ///@{
  void init(const std::vector<const MooseVariableBase *> & variables, const TagID tag);
  void init(const std::vector<MooseVariableBase *> & variables, const TagID tag)
  {
    init(std::vector<const MooseVariableBase *>(variables.begin(), variables.end()), tag);
  }
  void init(const std::vector<const MooseVariableFieldBase *> & variables, const TagID tag)
  {
    init(std::vector<const MooseVariableBase *>(variables.begin(), variables.end()), tag);
  }
  void init(const std::vector<MooseVariableFieldBase *> & variables, const TagID tag)
  {
    init(std::vector<const MooseVariableBase *>(variables.begin(), variables.end()), tag);
  }
  void init(const std::vector<const MooseVariableScalar *> & variables, const TagID tag)
  {
    init(std::vector<const MooseVariableBase *>(variables.begin(), variables.end()), tag);
  }
  void init(const std::vector<MooseVariableScalar *> & variables, const TagID tag)
  {
    init(std::vector<const MooseVariableBase *>(variables.begin(), variables.end()), tag);
  }
  ///@}
  /**
   * Initialize the variable with multiple MOOSE variables and vector tag name
   * @param variables The MOOSE variables
   * @param tag_name The vector tag name
   */
  ///@{
  void init(const std::vector<const MooseVariableBase *> & variables,
            const TagName & tag_name = Moose::SOLUTION_TAG);
  void init(const std::vector<MooseVariableBase *> & variables,
            const TagName & tag_name = Moose::SOLUTION_TAG);
  void init(const std::vector<const MooseVariableFieldBase *> & variables,
            const TagName & tag_name = Moose::SOLUTION_TAG);
  void init(const std::vector<MooseVariableFieldBase *> & variables,
            const TagName & tag_name = Moose::SOLUTION_TAG);
  void init(const std::vector<const MooseVariableScalar *> & variables,
            const TagName & tag_name = Moose::SOLUTION_TAG);
  void init(const std::vector<MooseVariableScalar *> & variables,
            const TagName & tag_name = Moose::SOLUTION_TAG);
  ///@}
  /**
   * Initialize the variable with default coupled values
   * @param values The default coupled values
   */
  ///@{
  void init(const std::vector<Real> & values, CoupleableKey);
  void init(const std::vector<Real> & values, ScalarCoupleableKey);
  ///@}
  /**
   * Initialize the variable with default coupled vector values
   * @param values The default coupled vector values
   */
  void init(const std::vector<Real3> & values, CoupleableKey);

  /**
   * Get the MOOSE variable of a component
   * @param comp The variable component
   * @returns The MOOSE variable
   */
  ///@{
  const MooseVariableBase * mooseVar(unsigned int comp = 0)
  {
    return _moose_var.size() ? _moose_var[comp] : nullptr;
  }
  const MooseVariableFieldBase * mooseFieldVar(unsigned int comp = 0)
  {
    return _moose_var.size() ? dynamic_cast<const MooseVariableFieldBase *>(_moose_var[comp])
                             : nullptr;
  }
  const MooseVariableScalar * mooseScalarVar(unsigned int comp = 0)
  {
    return _moose_var.size() ? dynamic_cast<const MooseVariableScalar *>(_moose_var[comp])
                             : nullptr;
  }
  ///@}

  /**
   * Get whether the variable is initialized
   * @returns Whether the variable is initialized
   */
  KOKKOS_FUNCTION bool initialized() const { return _initialized; }
  /**
   * Get whether the variable is coupled
   * @returns Whether the variable is coupled
   */
  KOKKOS_FUNCTION bool coupled() const { return _coupled; }
  /**
   * Get whether the variable is nodal
   * @returns Whether the variable is nodal
   */
  KOKKOS_FUNCTION bool nodal() const { return _nodal; }
  /**
   * Get whether the variable is scalar
   * @returns Whether the variable is scalar
   */
  KOKKOS_FUNCTION bool scalar() const { return _scalar; }
  /**
   * Get whether the tag is time derivative
   * @returns Whether the tag is time derivative
   */
  KOKKOS_FUNCTION bool dot() const { return _dot; }
  /**
   * Get whether the tag is old/older value
   * @returns Whether the tag is old/older value
   */
  KOKKOS_FUNCTION bool old() const { return _old; }
  /**
   * Get whether the variable is vector variable
   * @returns Whether the variable is vector variable
   */
  KOKKOS_FUNCTION bool vector() const { return _vector; }
  /**
   * Get the number of components
   * @returns The number of components
   */
  KOKKOS_FUNCTION unsigned int components() const { return _components; }
  /**
   * Get the vector tag ID
   * @returns The vector tag ID
   */
  KOKKOS_FUNCTION TagID tag() const { return _tag; }
  /**
   * Get the variable number of a component
   * @param comp The variable component
   * @returns The variable number
   */
  KOKKOS_FUNCTION unsigned int var(unsigned int comp = 0) const { return _var[comp]; }
  /**
   * Get the system number of a component
   * @param comp The variable component
   * @returns The system number
   */
  KOKKOS_FUNCTION unsigned int sys(unsigned int comp = 0) const { return _sys[comp]; }
  /**
   * Get the default value of a component
   * @param comp The variable component
   * @returns The default value
   */
  KOKKOS_FUNCTION Real value(unsigned int comp = 0) const
  {
    KOKKOS_ASSERT(!_coupled && !_vector);

    return _default_value[comp];
  }
  /**
   * Get the default vector value of a component
   * @param comp The variable component
   * @returns The default vector value
   */
  KOKKOS_FUNCTION Real3 vectorValue(unsigned int comp = 0) const
  {
    KOKKOS_ASSERT(!_coupled && _vector);

    return _default_vector_value[comp];
  }

private:
  /**
   * Whether the variable is initialized
   */
  bool _initialized = false;
  /**
   * Whether the variable is coupled
   */
  bool _coupled = false;
  /**
   * Whether the variable is nodal
   */
  bool _nodal = false;
  /**
   * Whether the variable is scalar
   */
  bool _scalar = false;
  /**
   * Whether the tag is time derivative
   */
  bool _dot = false;
  /**
   * Whether the tag is old/older value
   */
  bool _old = false;
  /**
   * Whether the variable is vector variable
   */
  bool _vector = false;
  /**
   * Number of components
   */
  unsigned int _components = 1;
  /**
   * Vector tag ID
   */
  TagID _tag = Moose::INVALID_TAG_ID;
  /**
   * MOOSE variable of each component
   */
  Array<const MooseVariableBase *> _moose_var;
  /**
   * Variable number of each component
   */
  Array<unsigned int> _var;
  /**
   * System number of each component
   */
  Array<unsigned int> _sys;
  /**
   * Default value of each component when the variable is not coupled
   */
  Array<Real> _default_value;
  /**
   * Default vector value of each component when the variable is not coupled
   */
  Array<Real3> _default_vector_value;
};

/**
 * Check the variables an object operates on against the private parameter '_allow_multi_variable',
 * and that an array variable is not specified together with other variables
 * @param object The object operating on the variables
 * @param variables The variables from the 'variable' or 'variables' parameter
 */
void checkVariableSpecification(const MooseBase & object,
                                const std::vector<MooseVariableFieldBase *> & variables);

} // namespace Moose::Kokkos
