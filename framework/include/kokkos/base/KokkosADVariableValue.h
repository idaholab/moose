//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosVariableValue.h"
#include "KokkosDenseADReal.h"
#include "KokkosADSlotBlock.h"

#include "libmesh/utility.h"

namespace Moose::Kokkos
{

/**
 * Slot tables of a pointwise AD residual object, one per component of its residual variable, or the
 * single slot table of a pointwise AD material. The AD accessors of the object register the
 * quadrature point quantities they read. In the table of a component, each nonlinear variable of
 * the object's system receives a slot block per quantity. The derivatives of the residual with
 * respect to the slots are contracted with the shape functions of the column variable of each
 * block. Each AD material property read by the object has a slot map per component and subdomain,
 * which maps its stored derivatives to the slots of the component. The blocks, the first slots of
 * the accessors, and the slot maps of all components are stored contiguously. A team selects the
 * table of its component by offsets into these arrays, whose addresses stay kernel parameters. An
 * array of per-component tables, read at the runtime component, makes the compiler hold the table
 * addresses in registers and raises the registers of the AD Jacobian loops.
 */
class ADSlotTables
{
public:
  /**
   * Start empty tables
   * @param components The number of components of the residual variable
   * @param accessors The number of registered accessors
   * @param properties The number of registered AD material property readers
   * @param subdomains The number of contiguous subdomains
   */
  void create(unsigned int components,
              unsigned int accessors,
              unsigned int properties,
              unsigned int subdomains);
  /**
   * Register a quadrature point quantity of a variable in the table of a component
   * @param comp The component of the residual variable
   * @param sys The system number of the variable
   * @param var The variable number in its system
   * @param gradient Whether the quantity is the gradient
   * @returns The first slot of the quantity
   */
  unsigned int add(unsigned int comp, unsigned int sys, unsigned int var, bool gradient);
  /**
   * Set the first slot of a registered accessor in the table of a component
   * @param comp The component of the residual variable
   * @param accessor The registration index of the accessor
   * @param first The first slot of its quantity, or libMesh::invalid_uint if it carries no
   * derivatives
   */
  void setAccessorFirst(unsigned int comp, unsigned int accessor, unsigned int first);
  /**
   * Set the slot map of a registered AD material property reader in the table of a component
   * @param comp The component of the residual variable
   * @param property The registration index of the reader
   * @param subdomain The contiguous subdomain ID
   * @param slots The slot of the reader for each stored derivative, or libMesh::invalid_uint
   */
  void setPropertySlots(unsigned int comp,
                        unsigned int property,
                        unsigned int subdomain,
                        const std::vector<unsigned int> & slots);
  /**
   * Copy the slot blocks, the first slots of the accessors, and the slot maps of the property
   * readers of all components to the device
   */
  void finalize();
  /**
   * Get the number of components
   */
  unsigned int numComponents() const { return _host_blocks.size(); }
  /**
   * Get the number of slots used by the quantities of a component
   */
  unsigned int numSlots(const unsigned int comp) const
  {
    return libmesh_vector_at(_num_slots, comp);
  }
  /**
   * Get the slot blocks of a component on host
   */
  const std::vector<ADSlotBlock> & hostBlocks(const unsigned int comp) const
  {
    return libmesh_vector_at(_host_blocks, comp);
  }
  /**
   * Get the first slot of a registered accessor in the table of a component on host, or
   * libMesh::invalid_uint if it carries no derivatives
   */
  unsigned int hostAccessorFirst(const unsigned int comp, const unsigned int accessor) const;
  /**
   * Get the slot map of a registered AD material property reader in the table of a component on
   * host
   */
  const std::vector<unsigned int> & hostPropertySlots(const unsigned int comp,
                                                      const unsigned int property,
                                                      const unsigned int subdomain) const
  {
    return libmesh_vector_at(_host_property_slots, propertyMap(comp, property, subdomain));
  }
  /**
   * Get the range of the slot blocks of a component
   */
  ///@{
  KOKKOS_FUNCTION unsigned int blockBegin(const unsigned int comp) const
  {
    return _block_offsets[comp];
  }
  KOKKOS_FUNCTION unsigned int blockEnd(const unsigned int comp) const
  {
    return _block_offsets[comp + 1];
  }
  ///@}
  /**
   * Get a slot block by its index over all components
   */
  KOKKOS_FUNCTION const ADSlotBlock & block(const unsigned int b) const { return _blocks[b]; }
  /**
   * Get the first slot of a registered accessor in the table of a component, or
   * libMesh::invalid_uint if it carries no derivatives
   */
  KOKKOS_FUNCTION unsigned int accessorFirst(const unsigned int comp,
                                             const unsigned int accessor) const;
  /**
   * Get the range of the slot map of a registered AD material property reader in the table of a
   * component, as indices into the entries of all slot maps
   */
  ///@{
  KOKKOS_FUNCTION unsigned int propertySlotsBegin(const unsigned int comp,
                                                  const unsigned int property,
                                                  const unsigned int subdomain) const
  {
    return _property_offsets[propertyMap(comp, property, subdomain)];
  }
  KOKKOS_FUNCTION unsigned int propertySlotsEnd(const unsigned int comp,
                                                const unsigned int property,
                                                const unsigned int subdomain) const
  {
    return _property_offsets[propertyMap(comp, property, subdomain) + 1];
  }
  ///@}
  /**
   * Get an entry of the slot maps by its index over all slot maps: the slot of the reader for a
   * stored derivative, or libMesh::invalid_uint
   */
  KOKKOS_FUNCTION unsigned int propertySlot(const unsigned int s) const
  {
    return _property_slots[s];
  }

private:
  /**
   * Get the index of the slot map of a property reader of a component in a subdomain
   */
  KOKKOS_FUNCTION unsigned int propertyMap(const unsigned int comp,
                                           const unsigned int property,
                                           const unsigned int subdomain) const
  {
    return (comp * _num_properties + property) * _num_subdomains + subdomain;
  }

  /// Slot blocks of each component
  std::vector<std::vector<ADSlotBlock>> _host_blocks;
  /// Number of slots of each component
  std::vector<unsigned int> _num_slots;
  /// First slot of each registered accessor, component by component
  std::vector<unsigned int> _host_accessor_first;
  /// Number of registered accessors
  unsigned int _num_accessors = 0;
  /// Slot map of each registered property reader in each contiguous subdomain, component by
  /// component
  std::vector<std::vector<unsigned int>> _host_property_slots;
  /// Number of registered property readers
  unsigned int _num_properties = 0;
  /// Number of contiguous subdomains
  unsigned int _num_subdomains = 0;
  /// Slot blocks of all components, component by component, on device
  Array<ADSlotBlock> _blocks;
  /// Index of the first slot block of each component, followed by the block count
  Array<unsigned int> _block_offsets;
  /// First slot of each registered accessor, component by component, on device
  Array<unsigned int> _accessor_first;
  /// Index of the first entry of each slot map, followed by the entry count
  Array<unsigned int> _property_offsets;
  /// Entries of all slot maps on device
  Array<unsigned int> _property_slots;
};

inline unsigned int
ADSlotTables::hostAccessorFirst(const unsigned int comp, const unsigned int accessor) const
{
  libmesh_assert_less(accessor, _num_accessors);
  return libmesh_vector_at(_host_accessor_first, comp * _num_accessors + accessor);
}

KOKKOS_FUNCTION inline unsigned int
ADSlotTables::accessorFirst(const unsigned int comp, const unsigned int accessor) const
{
  KOKKOS_ASSERT(accessor < _num_accessors);
  return _accessor_first[comp * _num_accessors + accessor];
}

/**
 * The slot table of one component of the residual variable, on device
 */
class ADSlotTable
{
public:
  /**
   * Constructor
   * @param tables The slot tables of the residual object
   * @param comp The component of the residual variable
   */
  KOKKOS_FUNCTION ADSlotTable(const ADSlotTables & tables, const unsigned int comp)
    : _tables(tables),
      _comp(comp),
      _block_begin(tables.blockBegin(comp)),
      _num_blocks(tables.blockEnd(comp) - _block_begin)
  {
  }
  /**
   * Get the first slot of a registered accessor, or libMesh::invalid_uint if it carries no
   * derivatives
   * @param accessor The registration index of the accessor
   */
  KOKKOS_FUNCTION unsigned int accessorFirst(const unsigned int accessor) const
  {
    return _tables.accessorFirst(_comp, accessor);
  }
  /**
   * Get the number of slot blocks
   */
  KOKKOS_FUNCTION unsigned int numBlocks() const { return _num_blocks; }
  /**
   * Get a slot block
   */
  KOKKOS_FUNCTION const ADSlotBlock & block(const unsigned int b) const
  {
    return _tables.block(_block_begin + b);
  }
  /**
   * Get the range of the slot map of a registered AD material property reader, as indices into the
   * entries of all slot maps
   * @param property The registration index of the reader
   * @param subdomain The contiguous subdomain ID
   */
  ///@{
  KOKKOS_FUNCTION unsigned int propertySlotsBegin(const unsigned int property,
                                                  const unsigned int subdomain) const
  {
    return _tables.propertySlotsBegin(_comp, property, subdomain);
  }
  KOKKOS_FUNCTION unsigned int propertySlotsEnd(const unsigned int property,
                                                const unsigned int subdomain) const
  {
    return _tables.propertySlotsEnd(_comp, property, subdomain);
  }
  ///@}
  /**
   * Get an entry of the slot maps by its index over all slot maps: the slot of the reader for a
   * stored derivative, or libMesh::invalid_uint
   */
  KOKKOS_FUNCTION unsigned int propertySlot(const unsigned int s) const
  {
    return _tables.propertySlot(s);
  }

private:
  /// Slot tables of the residual object
  const ADSlotTables & _tables;
  /// Component of the residual variable
  const unsigned int _comp;
  /// Index of the first slot block of the component
  const unsigned int _block_begin;
  /// Number of slot blocks of the component
  const unsigned int _num_blocks;
};

/**
 * Registration index and derivative seed of an AD accessor. The accessor keeps the index, by which
 * it finds its first slot in the slot table of the residual variable, so that copies of the
 * accessor stay valid.
 */
class ADAccessorSlot
{
public:
  /**
   * Set the registration of the accessor
   * @param index The registration index returned by the slot setup of the object
   * @param var The variable read by the accessor
   */
  void set(const unsigned int index, const Variable & var);
  /**
   * Refresh the seed of a time derivative from the time integrator, before the accessor is copied
   * to the device. The copy to the device runs only when a seed changed.
   * @param var The variable read by the accessor
   */
  void refresh(const Variable & var);
  /**
   * Get the registration index
   */
  KOKKOS_FUNCTION unsigned int index() const { return _index; }
  /**
   * Get the first slot of the quantity, or libMesh::invalid_uint if it carries no derivatives
   * @param table The slot table of the residual variable
   */
  KOKKOS_FUNCTION unsigned int first(const ADSlotTable & table) const
  {
    return table.accessorFirst(_index);
  }
  /**
   * Get the derivative of the quantity with respect to its first slot: the derivative of the time
   * derivative with respect to the solution for a time derivative tag, and one otherwise
   * @param comp The component of the variable read by the accessor
   */
  KOKKOS_FUNCTION Real seed(const unsigned int comp) const { return _dot ? _seed[comp] : 1; }

private:
  /**
   * Store the seed of each component on host
   * @param var The variable read by the accessor
   * @returns Whether a seed changed
   */
  bool store(const Variable & var);

  /// Registration index of the accessor
  unsigned int _index = libMesh::invalid_uint;
  /// Whether the accessor reads a time derivative
  bool _dot = false;
  /// Derivative of the time derivative of each component with respect to its solution
  Array<Real> _seed;
};

inline void
ADAccessorSlot::set(const unsigned int index, const Variable & var)
{
  _index = index;
  _dot = var.dot();
  if (!_dot)
    return;

  _seed.create(var.components());
  store(var);
  _seed.copyToDevice();
}

inline void
ADAccessorSlot::refresh(const Variable & var)
{
  if (_dot && store(var))
    _seed.copyToDevice();
}

inline bool
ADAccessorSlot::store(const Variable & var)
{
  bool changed = false;
  for (const auto comp : make_range(var.components()))
  {
    const auto * const moose_var = const_cast<Variable &>(var).mooseVar(comp);
    const Real seed = moose_var->sys().duDotDu(var.var(comp));
    changed = changed || _seed[comp] != seed;
    _seed[comp] = seed;
  }
  return changed;
}

/**
 * The datum of a pointwise AD object, which fixes the number of derivative slots of its dual
 * numbers and holds the slot table of its residual variable, or of the material
 * @tparam Base The plain datum: AssemblyDatum for residual objects, which assemble against test
 * and trial functions, and Datum for materials
 * @tparam n_slots The number of derivative slots
 */
template <typename Base, unsigned int n_slots>
class ADDatumBase : public Base
{
public:
  /// Number of derivative slots of the dual numbers, which the AD hooks and accessors read from the
  /// datum type
  static constexpr unsigned int slots = n_slots;

  /**
   * Constructor, which constructs the plain datum in place
   * @param table The slot table of the residual variable of the datum
   * @param args The constructor arguments of the plain datum of the element, side, or node. Pass a
   * host constant such as libMesh::invalid_uint as a prvalue. Device code cannot bind a reference
   * to it.
   */
  template <typename... Args>
  KOKKOS_FUNCTION ADDatumBase(const ADSlotTable & table, Args &&... args)
    : Base(std::forward<Args>(args)...), _table(table)
  {
  }

  /**
   * Get the slot table of the residual variable, or of the material
   */
  KOKKOS_FUNCTION const ADSlotTable & table() const { return _table; }
  /**
   * Get the component of a variable read by an AD accessor: the component of the residual variable
   * for a variable with several components, and zero otherwise or for a material
   * @param var The variable read by the accessor
   */
  KOKKOS_FUNCTION unsigned int accessorComp(const Variable & var) const;

private:
  /// Slot table of the residual variable, or of the material
  const ADSlotTable & _table;
};

template <typename Base, unsigned int n_slots>
KOKKOS_FUNCTION unsigned int
ADDatumBase<Base, n_slots>::accessorComp(const Variable & var) const
{
  if constexpr (std::is_base_of_v<AssemblyDatum, Base>)
    return var.components() > 1 ? this->comp() : 0;
  else
    return 0;
}

/**
 * The datum of a pointwise AD residual object
 * @tparam slots The number of derivative slots
 */
template <unsigned int slots>
using ADAssemblyDatum = ADDatumBase<AssemblyDatum, slots>;

/**
 * The datum of a pointwise AD material
 * @tparam slots The number of derivative slots
 */
template <unsigned int slots>
using ADMaterialDatum = ADDatumBase<Datum, slots>;

/**
 * Accessor of the quadrature point value of a variable as a dense dual number. A time derivative
 * tag seeds the value slot with the derivative of the time derivative with respect to the
 * solution. The number of derivative slots is that of the datum, which the residual object fixes.
 * The accessor of a variable with several components reads the component of the datum.
 */
class ADVariableValue
{
public:
  ADVariableValue() = default;
  /**
   * Constructor
   * @param value The plain value accessor of the variable
   */
  ADVariableValue(const VariableValue & value) : _value(value) {}
  /**
   * Copy constructor for parallel dispatch, which refreshes the seed of a time derivative
   */
  ADVariableValue(const ADVariableValue & object) : _value(object._value), _slot(object._slot)
  {
    _slot.refresh(_value.variable());
  }
  ADVariableValue & operator=(const ADVariableValue & object) = default;

  KOKKOS_FUNCTION operator bool() const { return static_cast<bool>(_value); }

  /**
   * Get the value at a quadrature point
   * @param datum The AD datum object of the current thread
   * @param qp The local quadrature point index
   * @returns The value, with its derivative with respect to the slots of the residual variable
   */
  template <typename ADDatum>
  KOKKOS_FUNCTION DenseADReal<ADDatum::slots> operator()(ADDatum & datum, unsigned int qp) const;

  KOKKOS_FUNCTION const Variable & variable() const { return _value.variable(); }

  /**
   * Set the registration of the accessor with the slot setup of its object
   * @param index The registration index
   */
  void setRegistration(const unsigned int index) { _slot.set(index, variable()); }
  /**
   * Get the registration index of the accessor
   */
  unsigned int registrationIndex() const { return _slot.index(); }

private:
  /// Plain value accessor
  VariableValue _value;
  /// Registration and seed of the value
  ADAccessorSlot _slot;
};

template <typename ADDatum>
KOKKOS_FUNCTION DenseADReal<ADDatum::slots>
ADVariableValue::operator()(ADDatum & datum, const unsigned int qp) const
{
  constexpr auto slots = ADDatum::slots;
  const auto comp = datum.accessorComp(_value.variable());

  return seededDenseADReal<slots>(_value(datum, qp), _slot.first(datum.table()), _slot.seed(comp));
}

/**
 * Accessor of the quadrature point gradient of a variable as a vector of dense dual numbers. Slot
 * k of the block holds component k. The accessor of a variable with several components reads the
 * component of the datum.
 */
class ADVariableGradient
{
public:
  ADVariableGradient() = default;
  /**
   * Constructor
   * @param gradient The plain gradient accessor of the variable
   */
  ADVariableGradient(const VariableGradient & gradient) : _gradient(gradient) {}
  /**
   * Copy constructor for parallel dispatch, which refreshes the seed of a time derivative
   */
  ADVariableGradient(const ADVariableGradient & object)
    : _gradient(object._gradient), _slot(object._slot)
  {
    _slot.refresh(_gradient.variable());
  }
  ADVariableGradient & operator=(const ADVariableGradient & object) = default;

  KOKKOS_FUNCTION operator bool() const { return static_cast<bool>(_gradient); }

  /**
   * Get the gradient at a quadrature point
   * @param datum The AD datum object of the current thread
   * @param qp The local quadrature point index
   * @returns The gradient, with its derivatives with respect to the slots of the residual variable
   */
  template <typename ADDatum>
  KOKKOS_FUNCTION DenseADReal3<ADDatum::slots> operator()(ADDatum & datum, unsigned int qp) const;

  KOKKOS_FUNCTION const Variable & variable() const { return _gradient.variable(); }

  /**
   * Set the registration of the accessor with the slot setup of its object
   * @param index The registration index
   */
  void setRegistration(const unsigned int index) { _slot.set(index, variable()); }
  /**
   * Get the registration index of the accessor
   */
  unsigned int registrationIndex() const { return _slot.index(); }

private:
  /// Plain gradient accessor
  VariableGradient _gradient;
  /// Registration and seed of the gradient
  ADAccessorSlot _slot;
};

template <typename ADDatum>
KOKKOS_FUNCTION DenseADReal3<ADDatum::slots>
ADVariableGradient::operator()(ADDatum & datum, const unsigned int qp) const
{
  constexpr auto slots = ADDatum::slots;
  const auto comp = datum.accessorComp(_gradient.variable());
  const Real3 grad = _gradient(datum, qp);
  const auto first = _slot.first(datum.table());
  const auto seed = _slot.seed(comp);

  DenseADReal3<slots> result;
  for (unsigned int k = 0; k < AD_GRADIENT_SLOTS; ++k)
    result(k) = seededDenseADReal<slots>(
        grad(k), first == libMesh::invalid_uint ? libMesh::invalid_uint : first + k, seed);

  return result;
}

} // namespace Moose::Kokkos
