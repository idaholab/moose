//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosMaterialProperty.h"
#include "KokkosDenseADReal.h"
#include "KokkosADVariableValue.h"

namespace Moose::Kokkos
{

/**
 * Get the name of the property holding the derivatives of a pointwise AD property
 * @param prop_name The name of the AD property, which holds its value
 */
inline std::string
adDerivativesPropertyName(const std::string & prop_name)
{
  return prop_name + "_ad_derivatives";
}

class ADMaterialPropertyReader;

/**
 * An input of a pointwise AD material property: an AD accessor of the declaring material, whose
 * quantity is one of those the property has derivatives with respect to, or an AD material property
 * read by the declaring material, all of whose inputs the property depends on
 */
class ADPropertyInput
{
public:
  /**
   * Constructor
   * @param value The AD accessor of a variable value
   */
  ADPropertyInput(const ADVariableValue & value)
    : _accessor(value.registrationIndex()), _gradient(false)
  {
  }
  /**
   * Constructor
   * @param gradient The AD accessor of a variable gradient
   */
  ADPropertyInput(const ADVariableGradient & gradient)
    : _accessor(gradient.registrationIndex()), _gradient(true)
  {
  }
  /**
   * Constructor
   * @param property The reader of an AD material property
   */
  ADPropertyInput(const ADMaterialPropertyReader & property);

  /**
   * Get whether the input is an AD accessor
   */
  bool isAccessor() const { return _accessor != libMesh::invalid_uint; }
  /**
   * Get the registration index of the accessor, or of the property reader
   */
  unsigned int index() const { return isAccessor() ? _accessor : _property; }
  /**
   * Get whether the accessor reads a gradient
   */
  bool gradient() const { return _gradient; }
  /**
   * Get the slot blocks of the stored derivatives of the property in each subdomain, or nullptr for
   * an accessor or a constant property, which carries no derivatives
   */
  const std::unordered_map<SubdomainID, std::vector<ADSlotBlock>> * propertyInputs() const
  {
    return _property_inputs;
  }

private:
  /// Registration index of the accessor, or libMesh::invalid_uint for a property
  unsigned int _accessor = libMesh::invalid_uint;
  /// Whether the accessor reads a gradient
  bool _gradient = false;
  /// Registration index of the property reader, or libMesh::invalid_uint for an accessor
  unsigned int _property = libMesh::invalid_uint;
  /// Slot blocks of the stored derivatives of the property, owned by its property record
  const std::unordered_map<SubdomainID, std::vector<ADSlotBlock>> * _property_inputs = nullptr;
};

/**
 * Writeable access to a pointwise AD property at a quadrature point, which stores the value and
 * the derivatives of a dual number of the declaring material with respect to its slots
 * @tparam ADDatum The AD datum type of the declaring material, which fixes its number of derivative
 * slots
 */
template <typename ADDatum>
class ADMaterialPropertyValue
{
public:
  /// Number of derivative slots of the declaring material
  static constexpr unsigned int slots = ADDatum::slots;

  /**
   * Constructor
   * @param value The property holding the value
   * @param derivatives The property holding the derivatives
   * @param map The storage index of the derivative with respect to each slot of the material
   * @param datum The AD datum object of the current thread
   * @param qp The local quadrature point index
   */
  KOKKOS_FUNCTION ADMaterialPropertyValue(const MaterialProperty<Real> & value,
                                          const MaterialProperty<Real, 1> & derivatives,
                                          const Array<unsigned int> & map,
                                          ADDatum & datum,
                                          const unsigned int qp)
    : _value(value, datum, qp),
      _derivatives(derivatives, datum, qp),
      _map(map)
  {
  }

  /**
   * Store a dual number
   * @param dual The value with its derivatives with respect to the slots of the material
   */
  KOKKOS_FUNCTION void operator=(const DenseADReal<slots> & dual);

private:
  /**
   * Store the derivative with respect to a slot
   * @param slot The slot
   * @param d The derivative
   */
  KOKKOS_FUNCTION void store(const unsigned int slot, const Real d);

  /// Value of the property
  MaterialPropertyValue<Real, 0> _value;
  /// Derivatives of the property
  MaterialPropertyValue<Real, 1> _derivatives;
  /// Storage index of the derivative with respect to each slot of the material, or
  /// libMesh::invalid_uint for a slot outside the input list
  const Array<unsigned int> & _map;
};

template <typename ADDatum>
KOKKOS_FUNCTION void
ADMaterialPropertyValue<ADDatum>::operator=(const DenseADReal<slots> & dual)
{
  _value = denseADValue(dual);

  KOKKOS_ASSERT(_map.size() >= slots);

  for (unsigned int s = 0; s < slots; ++s)
    store(s, denseADDerivative(dual, s));
}

template <typename ADDatum>
KOKKOS_FUNCTION void
ADMaterialPropertyValue<ADDatum>::store(const unsigned int slot, const Real d)
{
  if (_map[slot] != libMesh::invalid_uint)
    _derivatives(_map[slot]) = d;
#ifndef NDEBUG
  else if (d != 0)
    ::Kokkos::abort("A Kokkos AD material property has a derivative with respect to a "
                    "quadrature point quantity missing from the input list of its "
                    "declaration. Add the accessor of the quantity to the input list.");
#endif
}

/**
 * A pointwise AD material property, declared by a Kokkos AD material. The value is an ordinary
 * property of the declared name, which any consumer reads; the derivatives are a companion property
 * named by adDerivativesPropertyName(), with one entry per slot of the declaring material, or per
 * slot of the inputs of the property when its declaration lists them. The record of the companion
 * lists the quadrature point quantity of each block of stored derivatives in each subdomain.
 * @tparam T The property data type
 */
template <typename T>
class ADMaterialProperty
{
  static_assert(std::is_same_v<T, Real>, "Kokkos AD material properties are of type Real.");

public:
  ADMaterialProperty() = default;
  /**
   * Constructor
   * @param value The property holding the value
   * @param derivatives The property holding the derivatives
   * @param map The storage index of the derivative with respect to each slot of the material
   */
  ADMaterialProperty(const MaterialProperty<Real> & value,
                     const MaterialProperty<Real, 1> & derivatives,
                     const Array<unsigned int> & map)
    : _value(value), _derivatives(derivatives), _map(map)
  {
  }

#ifdef MOOSE_KOKKOS_SCOPE
  /**
   * Get writeable access to the property at a quadrature point
   * @param datum The AD datum object of the current thread
   * @param qp The local quadrature point index
   */
  template <typename ADDatum>
  KOKKOS_FUNCTION ADMaterialPropertyValue<ADDatum> operator()(ADDatum & datum,
                                                              const unsigned int qp) const
  {
    return ADMaterialPropertyValue<ADDatum>(_value, _derivatives, _map, datum, qp);
  }
#endif

private:
  /// Property holding the value
  MaterialProperty<Real> _value;
  /// Property holding the derivatives
  MaterialProperty<Real, 1> _derivatives;
  /// Storage index of the derivative with respect to each slot of the material, shared with the
  /// declaring material, which fills it during initial setup
  Array<unsigned int> _map;
};

/**
 * Read access to a pointwise AD material property by a pointwise AD object, which assembles the
 * stored value and derivatives into a dual number of the slots of the reader through the slot map
 * of the subdomain. In the displaced instantiation, the property holds a dual slot of its own. The
 * reader records the stored derivatives, which the chain rule after the hooks maps to the true
 * slots.
 */
class ADMaterialPropertyReader
{
public:
  ADMaterialPropertyReader() = default;
  /**
   * Constructor
   * @param value The property holding the value
   * @param derivatives The property holding the derivatives
   */
  ADMaterialPropertyReader(const MaterialProperty<Real> & value,
                           const MaterialProperty<Real, 1> & derivatives)
    : _value(value), _derivatives(derivatives)
  {
  }
  /**
   * Constructor for a constant property, which carries no derivatives
   * @param value The constant value
   */
  ADMaterialPropertyReader(const Real value) : _value(value) {}

  /**
   * Get the property holding the derivatives
   */
  const MaterialProperty<Real, 1> & derivatives() const { return _derivatives; }
  /**
   * Set the registration index of the reader with the slot setup of its object
   */
  void setRegistration(const unsigned int index) { _index = index; }
  /**
   * Get the registration index of the reader, or libMesh::invalid_uint for a constant property
   */
  unsigned int registrationIndex() const { return _index; }

#ifdef MOOSE_KOKKOS_SCOPE
  /**
   * Get the property at a quadrature point
   * @param datum The AD datum object of the current thread
   * @param qp The local quadrature point index
   * @returns The property, with its derivatives with respect to the slots of the reader
   */
  template <typename ADDatum>
  KOKKOS_FUNCTION DenseADReal<ADDatum::slots> operator()(ADDatum & datum,
                                                         const unsigned int qp) const;
#endif

private:
  /// Property holding the value
  MaterialProperty<Real> _value;
  /// Property holding the derivatives
  MaterialProperty<Real, 1> _derivatives;
  /// Registration index of the reader with the slot setup of its object, by which it finds its
  /// slot map in the slot table
  unsigned int _index = libMesh::invalid_uint;
};

#ifdef MOOSE_KOKKOS_SCOPE
template <typename ADDatum>
KOKKOS_FUNCTION DenseADReal<ADDatum::slots>
ADMaterialPropertyReader::operator()(ADDatum & datum, const unsigned int qp) const
{
  constexpr auto slots = ADDatum::slots;
  DenseADReal<slots> result = Real(_value(datum, qp));

  if constexpr (slots > 0)
  {
    result.derivatives() = 0;

    if (!_derivatives)
      return result;

    const auto & table = datum.table();
    const auto begin = table.propertySlotsBegin(_index, datum.subdomain());
    const auto end = table.propertySlotsEnd(_index, datum.subdomain());

    // The displaced instantiation seeds the dual slot of the property and records its stored
    // derivatives, which the chain rule maps to the true slots
    if constexpr (ADDatum::chained)
    {
      auto & chain = datum.chain();
      constexprIndex<slots>(table.propertyDual(_index),
                            [&](auto s)
                            {
                              result.derivatives()[s] = 1;
                              if (begin != end)
                                chain.derivatives[s] = &_derivatives(datum, qp)(0);
                            });
    }
    else
    {
      const auto derivatives = _derivatives(datum, qp);

      for (unsigned int s = begin; s < end; ++s)
        if (const auto slot = table.propertySlot(s); slot != libMesh::invalid_uint)
          constexprIndex<slots>(slot,
                                [&](auto t) { result.derivatives()[t] += derivatives(s - begin); });
    }
  }

  return result;
}
#endif

inline ADPropertyInput::ADPropertyInput(const ADMaterialPropertyReader & property)
  : _property(property.registrationIndex()),
    _property_inputs(_property == libMesh::invalid_uint ? nullptr
                                                        : &property.derivatives().adInputs())
{
}

} // namespace Moose::Kokkos
