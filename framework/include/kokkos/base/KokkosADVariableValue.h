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
 * A dual slot of the instantiation of a pointwise AD object that carries the displacement
 * derivatives. Its dual numbers hold intermediate quantities, whose derivatives map to the true
 * slots of the slot table after the hooks are evaluated.
 */
struct ADDualSlot
{
  /// Quantity held by a dual slot
  enum class Kind : unsigned char
  {
    /// No quantity, for the slots beyond those assigned
    NONE,
    /// The value of a variable, whose derivative is that of its true slot
    VALUE,
    /// A component of the gradient of a variable on the configuration
    GRADIENT,
    /// A component of the quadrature point position on the configuration
    POSITION,
    /// An AD material property, whose stored derivatives map to the true slots
    PROPERTY
  };

  /// Quantity held by the slot
  Kind kind = Kind::NONE;
  /// For VALUE, the true slot. For GRADIENT, the first true slot of the reference gradient, or
  /// libMesh::invalid_uint if it carries no derivatives. For POSITION, the displacement component.
  /// For PROPERTY, the registration index of the property reader.
  unsigned int target = libMesh::invalid_uint;
  /// For GRADIENT, the component of the gradient
  unsigned int component = 0;
};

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
   * Leave unused slots in the table of a component so that the next registered quantity starts at
   * a given slot
   * @param comp The component of the residual variable
   * @param first The slot at which the next registered quantity starts
   */
  void reserve(const unsigned int comp, const unsigned int first);
  /**
   * Register the displacements of the current configuration in the table of a component. Their
   * values and reference gradients occupy the AD_DISPLACEMENT_SLOTS slots following those of the
   * accessors. Register them only when at least one displacement component is seeded.
   * @param comp The component of the residual variable
   * @param components The system and variable numbers of each displacement component
   * @param seeded Whether each displacement component carries derivatives, which holds for the
   * nonlinear displacements of the residual system that the coupling matrix couples to the
   * component of the residual variable
   */
  void addDisplacements(unsigned int comp,
                        const std::vector<std::pair<unsigned int, unsigned int>> & components,
                        const std::vector<bool> & seeded);
  /**
   * Set the dual slots of the instantiation carrying the displacement derivatives in the table of
   * a component
   * @param comp The component of the residual variable
   * @param slots The quantity of each dual slot, padded to the number of dual slots
   * @param accessor_dual The first dual slot of each registered accessor, or libMesh::invalid_uint
   * @param property_dual The dual slot of each registered property reader
   * @param position_dual The first dual slot of the position, or libMesh::invalid_uint
   */
  void setDualSlots(unsigned int comp,
                    const std::vector<ADDualSlot> & slots,
                    const std::vector<unsigned int> & accessor_dual,
                    const std::vector<unsigned int> & property_dual,
                    unsigned int position_dual);
  /**
   * Copy the slot blocks, the first slots of the accessors, and the slot maps of the property
   * readers of all components to the device, together with the displacement and dual slots when a
   * component has displacement slots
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
   * Get the first slot of the value of a displacement component in the table of a component on
   * host, or libMesh::invalid_uint if the displacement component carries no derivatives
   */
  unsigned int hostDisplacementFirst(const unsigned int comp, const unsigned int c) const
  {
    return libmesh_vector_at(_host_displacement_first, comp * displacement_components + c);
  }
  /**
   * Get whether a component has displacement slots, so that the object dispatches the
   * instantiation carrying them
   */
  KOKKOS_FUNCTION bool hasDisplacements() const { return _has_displacements; }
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
  /**
   * Get the first slot of the value of a displacement component in the table of a component, or
   * libMesh::invalid_uint if the displacement component carries no derivatives
   */
  KOKKOS_FUNCTION unsigned int displacementValueSlot(const unsigned int comp,
                                                     const unsigned int c) const
  {
    return _displacement_first[comp * displacement_components + c];
  }
  /**
   * Get the first slot of the reference gradient of a displacement component in the table of a
   * component, or libMesh::invalid_uint if the displacement component carries no derivatives
   */
  KOKKOS_FUNCTION unsigned int displacementGradientSlot(const unsigned int comp,
                                                        const unsigned int c) const;
  /**
   * Get the quantity of a dual slot of the instantiation carrying the displacement derivatives in
   * the table of a component
   */
  KOKKOS_FUNCTION const ADDualSlot & dual(const unsigned int comp, const unsigned int s) const;
  /**
   * Get the first dual slot of a registered accessor in the instantiation carrying the
   * displacement derivatives in the table of a component, or libMesh::invalid_uint if it carries
   * no derivatives
   */
  KOKKOS_FUNCTION unsigned int accessorDual(const unsigned int comp,
                                            const unsigned int accessor) const;
  /**
   * Get the dual slot of a registered property reader in the instantiation carrying the
   * displacement derivatives in the table of a component
   */
  KOKKOS_FUNCTION unsigned int propertyDual(const unsigned int comp,
                                            const unsigned int property) const;
  /**
   * Get the first dual slot of the position in the instantiation carrying the displacement
   * derivatives in the table of a component, or libMesh::invalid_uint if the instantiation has no
   * position slots
   */
  KOKKOS_FUNCTION unsigned int positionDual(const unsigned int comp) const
  {
    return _position_dual[comp];
  }

private:
  /// Largest number of displacement components
  static constexpr unsigned int displacement_components =
      AD_DISPLACEMENT_SLOTS / (AD_VALUE_SLOTS + AD_GRADIENT_SLOTS);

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
  /// First slot of each displacement component, or libMesh::invalid_uint, component by component
  std::vector<unsigned int> _host_displacement_first;
  /// Whether a component has displacement slots
  bool _has_displacements = false;
  /// Quantity of each dual slot of the instantiation carrying the displacement derivatives, for
  /// each component
  std::vector<std::vector<ADDualSlot>> _host_dual;
  /// First dual slot of each registered accessor, component by component
  std::vector<unsigned int> _host_accessor_dual;
  /// Dual slot of each registered property reader, component by component
  std::vector<unsigned int> _host_property_dual;
  /// First dual slot of the position of each component, or libMesh::invalid_uint
  std::vector<unsigned int> _host_position_dual;
  /// Number of dual slots of each component
  unsigned int _num_dual = 0;
  /// First slot of each displacement component, component by component, on device
  Array<unsigned int> _displacement_first;
  /// Quantity of each dual slot, component by component, on device
  Array<ADDualSlot> _dual;
  /// First dual slot of each registered accessor, component by component, on device
  Array<unsigned int> _accessor_dual;
  /// Dual slot of each registered property reader, component by component, on device
  Array<unsigned int> _property_dual;
  /// First dual slot of the position of each component on device
  Array<unsigned int> _position_dual;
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

inline void
ADSlotTables::reserve(const unsigned int comp, const unsigned int first)
{
  auto & num_slots = libmesh_vector_at(_num_slots, comp);
  num_slots = std::max(num_slots, first);
}

KOKKOS_FUNCTION inline unsigned int
ADSlotTables::displacementGradientSlot(const unsigned int comp, const unsigned int c) const
{
  const auto first = displacementValueSlot(comp, c);
  return first == libMesh::invalid_uint ? libMesh::invalid_uint : first + AD_VALUE_SLOTS;
}

KOKKOS_FUNCTION inline const ADDualSlot &
ADSlotTables::dual(const unsigned int comp, const unsigned int s) const
{
  KOKKOS_ASSERT(s < _num_dual);
  return _dual[comp * _num_dual + s];
}

KOKKOS_FUNCTION inline unsigned int
ADSlotTables::accessorDual(const unsigned int comp, const unsigned int accessor) const
{
  KOKKOS_ASSERT(accessor < _num_accessors);
  return _accessor_dual[comp * _num_accessors + accessor];
}

KOKKOS_FUNCTION inline unsigned int
ADSlotTables::propertyDual(const unsigned int comp, const unsigned int property) const
{
  KOKKOS_ASSERT(property < _num_properties);
  return _property_dual[comp * _num_properties + property];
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
  /**
   * Get the first slot of the value of a displacement component, or libMesh::invalid_uint if the
   * displacement component carries no derivatives
   */
  KOKKOS_FUNCTION unsigned int displacementValueSlot(const unsigned int c) const
  {
    return _tables.displacementValueSlot(_comp, c);
  }
  /**
   * Get the first slot of the reference gradient of a displacement component, or
   * libMesh::invalid_uint if the displacement component carries no derivatives
   */
  KOKKOS_FUNCTION unsigned int displacementGradientSlot(const unsigned int c) const
  {
    return _tables.displacementGradientSlot(_comp, c);
  }
  /**
   * Get the quantity of a dual slot of the instantiation carrying the displacement derivatives
   */
  KOKKOS_FUNCTION const ADDualSlot & dual(const unsigned int s) const
  {
    return _tables.dual(_comp, s);
  }
  /**
   * Get the first dual slot of a registered accessor in the instantiation carrying the
   * displacement derivatives, or libMesh::invalid_uint if it carries no derivatives
   * @param accessor The registration index of the accessor
   */
  KOKKOS_FUNCTION unsigned int accessorDual(const unsigned int accessor) const
  {
    return _tables.accessorDual(_comp, accessor);
  }
  /**
   * Get the dual slot of a registered property reader in the instantiation carrying the
   * displacement derivatives
   * @param property The registration index of the reader
   */
  KOKKOS_FUNCTION unsigned int propertyDual(const unsigned int property) const
  {
    return _tables.propertyDual(_comp, property);
  }
  /**
   * Get the first dual slot of the position in the instantiation carrying the displacement
   * derivatives, or libMesh::invalid_uint if the instantiation has no position slots
   */
  KOKKOS_FUNCTION unsigned int positionDual() const { return _tables.positionDual(_comp); }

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
 * Plain values that a pointwise AD object records at a quadrature point while its hooks are
 * evaluated with the dual slots of the displaced instantiation. The chain rule after the hooks
 * reads them to map the derivatives with respect to the dual slots to the true slots.
 * @tparam slots The number of dual slots
 */
template <unsigned int slots>
struct ADChainRecord
{
  /// Value of each gradient dual slot on the configuration, zero for other slots
  Real value[slots > 0 ? slots : 1] = {};
  /// Stored derivatives of the property of each property dual slot at the quadrature point, or
  /// nullptr. They are contiguous in the property storage.
  const Real * derivatives[slots > 0 ? slots : 1] = {};
};

/**
 * The datum of a pointwise AD object, which fixes the number of derivative slots of its dual
 * numbers and holds the slot table of its residual variable, or of the material. The instantiation
 * carrying the displacement derivatives has intermediate dual slots:
 * - the value of each variable,
 * - the gradient of each gradient accessor on the configuration,
 * - the position,
 * - each AD material property.
 * The datum then holds a chain record. The accessors seed the dual slots and record their plain
 * values in it. Otherwise the dual slots are the true slots, and the geometry is plain. Both
 * properties are template parameters, so that the accessors select their branch at compile time
 * and stay small enough to inline. A device function that does not inline takes the datum by
 * reference and places it in local memory.
 * @tparam Base The plain datum: AssemblyDatum for residual objects, which assemble against test
 * and trial functions, and Datum for materials
 * @tparam n_slots The number of derivative slots
 * @tparam is_chained Whether the dual slots are the intermediate slots of the instantiation
 * carrying the displacement derivatives
 * @tparam is_displaced Whether the instantiation is compiled for the current configuration, on
 * which the accessors compose the deformation gradient into the dual numbers
 */
template <typename Base, unsigned int n_slots, bool is_chained = false, bool is_displaced = false>
class ADDatumBase : public Base
{
public:
  /// Number of derivative slots of the dual numbers, which the AD hooks and accessors read from the
  /// datum type
  static constexpr unsigned int slots = n_slots;
  /// Whether the dual slots are intermediate slots, which the chain rule maps to the true slots
  static constexpr bool chained = is_chained;
  /// Whether the instantiation is compiled for the current configuration
  static constexpr bool displaced = is_displaced;
  /// Type of the quadrature point position: dual numbers only in the instantiation carrying the
  /// displacement derivatives, whose position slots differentiate it. Elsewhere the position has no
  /// derivatives, so plain reals keep zero derivative products out of the hooks.
  using QPoint = std::conditional_t<chained && displaced, DenseADReal3<n_slots>, Real3>;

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
    // On the current configuration the position carries displacement derivatives only as a dual
    // number
    if constexpr (chained)
      this->adDisplaced(displaced);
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
  /**
   * Get the chain record of the instantiation carrying the displacement derivatives
   */
  KOKKOS_FUNCTION ADChainRecord<n_slots> & chain();

  /**
   * Get the quadrature point coordinates on the configuration. In the instantiation carrying the
   * displacement derivatives, they are dual numbers whose position slots carry their derivatives.
   * @param qp The local quadrature point index
   */
  KOKKOS_FUNCTION QPoint adQPoint(const unsigned int qp);

  /**
   * Map the derivatives of dual numbers with respect to the dual slots of the displaced
   * instantiation to the true slots of the slot table. Let g = F^{-T} G be the gradient of an
   * accessor on the configuration, with reference gradient G and F = I + grad_X u. Then
   *
   *   df/dG_k            = sum_i df/dg_i (F^{-1})_{ki}
   *   df/d(grad_X u_c)_d = -g_c sum_i df/dg_i (F^{-1})_{di}
   *
   * The position x = X + u gives df/du_c = df/dx_c. The stored derivatives of a property give
   * the derivatives with respect to its inputs.
   * @param qp The local quadrature point index
   * @param f The dual numbers
   * @param add The function that adds a derivative with respect to a true slot, called as
   * add(index of the dual number, slot, derivative)
   */
  template <unsigned int n, typename Accumulate>
  KOKKOS_FUNCTION void
  chainDerivatives(const unsigned int qp, const DenseADReal<slots> (&f)[n], Accumulate && add);

  /**
   * Add the derivatives of the JxW weight and of the map to the reference element with respect to
   * the displacement slots to the derivatives of the residual coefficients
   * @param qp The local quadrature point index
   * @param coef The JxW-weighted coefficients: the value coefficient followed by the gradient
   * coefficient mapped to the reference element
   * @param grad The JxW-weighted gradient coefficient before the map
   * @param add The function adding a derivative of a coefficient with respect to a true slot,
   * called as add(coefficient, slot, derivative)
   */
  template <typename Accumulate>
  KOKKOS_FUNCTION void geometryDerivatives(const unsigned int qp,
                                           const Real (&coef)[4],
                                           const Real3 & grad,
                                           Accumulate && add);

private:
  /// Slot table of the residual variable, or of the material
  const ADSlotTable & _table;
  /// Placeholder of the chain record outside the chained instantiation
  struct NoChainRecord
  {
  };

  /// Chain record of the instantiation carrying the displacement derivatives
  std::conditional_t<chained, ADChainRecord<slots>, NoChainRecord> _chain;
};

template <typename Base, unsigned int n_slots, bool is_chained, bool is_displaced>
KOKKOS_FUNCTION unsigned int
ADDatumBase<Base, n_slots, is_chained, is_displaced>::accessorComp(const Variable & var) const
{
  if constexpr (std::is_base_of_v<AssemblyDatum, Base>)
    return var.components() > 1 ? this->comp() : 0;
  else
    return 0;
}

template <typename Base, unsigned int n_slots, bool is_chained, bool is_displaced>
KOKKOS_FUNCTION ADChainRecord<n_slots> &
ADDatumBase<Base, n_slots, is_chained, is_displaced>::chain()
{
  static_assert(chained, "Only a chained AD datum holds a chain record.");
  return _chain;
}

template <typename Base, unsigned int n_slots, bool is_chained, bool is_displaced>
KOKKOS_FUNCTION typename ADDatumBase<Base, n_slots, is_chained, is_displaced>::QPoint
ADDatumBase<Base, n_slots, is_chained, is_displaced>::adQPoint(const unsigned int qp)
{
  if constexpr (chained && displaced)
  {
    const auto first = _table.positionDual();
    if (first == libMesh::invalid_uint)
      ::Kokkos::abort("A pointwise AD Kokkos object read the quadrature point position on the "
                      "current configuration, but its max_ad_displaced_slots leaves no slots for "
                      "the position. Remove max_ad_displaced_slots from the class, or increase "
                      "it by 3.");

    const Real3 x = this->current_q_point(qp);
    DenseADReal3<slots> result;
    for (unsigned int c = 0; c < AD_POSITION_SLOTS; ++c)
      result(c) = seededDenseADReal<slots>(x(c), first + c, 1);

    return result;
  }
  else
    return this->q_point(qp);
}

template <typename Base, unsigned int slots, bool is_chained, bool is_displaced>
template <unsigned int n, typename Accumulate>
KOKKOS_FUNCTION void
ADDatumBase<Base, slots, is_chained, is_displaced>::chainDerivatives(
    const unsigned int qp, const DenseADReal<slots> (&f)[n], Accumulate && add)
{
  static_assert(chained, "Only a chained AD datum maps the dual slots to the true slots.");

  if constexpr (slots > 0)
  {
    const auto & disp = this->_deformation.displacements();
    const auto & F_inv = this->F_inv(qp);

    // F^{-1} applied to the derivatives with respect to the gradient of the current accessor. Its
    // three dual slots are consecutive.
    Real h[n][3] = {};

    constexprFor<slots>(
        [&](auto slot)
        {
          constexpr unsigned int s = decltype(slot)::value;
          const auto & dual = _table.dual(s);

          switch (dual.kind)
          {
            case ADDualSlot::Kind::VALUE:
              for (unsigned int t = 0; t < n; ++t)
                add(t, dual.target, f[t].derivatives()[s]);
              break;

            case ADDualSlot::Kind::POSITION:
              if (const auto vs = _table.displacementValueSlot(dual.target);
                  vs != libMesh::invalid_uint)
                for (unsigned int t = 0; t < n; ++t)
                  add(t, vs, f[t].derivatives()[s]);
              break;

            case ADDualSlot::Kind::PROPERTY:
              if (const Real * const stored = _chain.derivatives[s])
              {
                const auto begin = _table.propertySlotsBegin(dual.target, this->subdomain());
                const auto end = _table.propertySlotsEnd(dual.target, this->subdomain());
                for (unsigned int m = begin; m < end; ++m)
                  if (const auto slot = _table.propertySlot(m); slot != libMesh::invalid_uint)
                    for (unsigned int t = 0; t < n; ++t)
                      add(t, slot, f[t].derivatives()[s] * stored[m - begin]);
              }
              break;

            case ADDualSlot::Kind::GRADIENT:
            {
              // A runtime component index would place F_inv, with the datum, in local memory
              Real3 F_inv_column;
              constexprIndex<3>(dual.component,
                                [&](auto c)
                                {
                                  for (unsigned int k = 0; k < 3; ++k)
                                    F_inv_column(k) = F_inv(k, c);
                                });

              for (unsigned int t = 0; t < n; ++t)
                for (unsigned int k = 0; k < 3; ++k)
                  h[t][k] += F_inv_column(k) * f[t].derivatives()[s];

              // The last component of the accessor flushes its reference and deformation terms
              if (dual.component == AD_GRADIENT_SLOTS - 1)
              {
                if (dual.target != libMesh::invalid_uint)
                  for (unsigned int t = 0; t < n; ++t)
                    for (unsigned int k = 0; k < 3; ++k)
                      add(t, dual.target + k, h[t][k]);

                if constexpr (displaced && s + 1 >= AD_GRADIENT_SLOTS)
                  for (unsigned int c = 0; c < disp.components(); ++c)
                    if (const auto gs = _table.displacementGradientSlot(c);
                        gs != libMesh::invalid_uint)
                    {
                      // The chain record is a datum member, so a runtime index into it would
                      // place the datum in local memory
                      constexpr unsigned int first = s + 1 - AD_GRADIENT_SLOTS;
                      Real g_c = 0;
                      constexprIndex<AD_GRADIENT_SLOTS>(
                          c, [&](auto i) { g_c = _chain.value[first + decltype(i)::value]; });
                      for (unsigned int t = 0; t < n; ++t)
                        for (unsigned int k = 0; k < 3; ++k)
                          add(t, gs + k, -g_c * h[t][k]);
                    }

                for (unsigned int t = 0; t < n; ++t)
                  for (unsigned int k = 0; k < 3; ++k)
                    h[t][k] = 0;
              }
              break;
            }

            case ADDualSlot::Kind::NONE:
              break;
          }
        });
  }
}

template <typename Base, unsigned int slots, bool is_chained, bool is_displaced>
template <typename Accumulate>
KOKKOS_FUNCTION void
ADDatumBase<Base, slots, is_chained, is_displaced>::geometryDerivatives(const unsigned int qp,
                                                                        const Real (&coef)[4],
                                                                        const Real3 & grad,
                                                                        Accumulate && add)
{
  if constexpr (!displaced)
    return;

  const auto & disp = this->_deformation.displacements();
  const auto & F_inv = this->F_inv(qp);
  const auto & dxi_dx = this->dxi_dx(qp);
  const auto & grad_log_coord = this->grad_log_coord(qp);
  const Real3 normal = this->isSide() ? this->normals(qp) : Real3(0);

  // The coefficients are linear in JxW, whose logarithm has the derivatives
  //
  //   d(ln JxW)/du_c             = (grad ln coord)_c
  //   d(ln JxW)/d(grad_X u_c)_d  = (F^{-1})_{dc} - n_c (n . (F^{-T})_{:,d})
  //
  // where the normal term applies on sides only. The map to the reference element, dxi/dx =
  // F^{-T} dxi/dX, has d(dxi/dx)_{ci}/d(grad_X u_c)_d = -(dxi/dx)_{ci} (F^{-1})_{d:}.
  for (unsigned int c = 0; c < disp.components(); ++c)
  {
    // Gather the entries of component c, since a runtime component index would place the
    // geometry, with the datum, in local memory
    Real grad_log_coord_c = 0, normal_c = 0;
    Real3 F_inv_column, dxi_dx_row;
    constexprIndex<3>(c,
                      [&](auto i)
                      {
                        grad_log_coord_c = grad_log_coord(i);
                        normal_c = normal(i);
                        for (unsigned int k = 0; k < 3; ++k)
                        {
                          F_inv_column(k) = F_inv(k, i);
                          dxi_dx_row(k) = dxi_dx(i, k);
                        }
                      });

    if (const auto vs = _table.displacementValueSlot(c); vs != libMesh::invalid_uint)
      for (unsigned int t = 0; t < 4; ++t)
        add(t, vs, coef[t] * grad_log_coord_c);

    if (const auto gs = _table.displacementGradientSlot(c); gs != libMesh::invalid_uint)
      for (unsigned int d = 0; d < 3; ++d)
      {
        Real dlog = F_inv_column(d);
        if (this->isSide())
        {
          Real n_col = 0;
          for (unsigned int k = 0; k < 3; ++k)
            n_col += normal(k) * F_inv(d, k);
          dlog -= normal_c * n_col;
        }

        Real F_inv_grad_d = 0;
        for (unsigned int k = 0; k < 3; ++k)
          F_inv_grad_d += F_inv(d, k) * grad(k);

        add(0, gs + d, coef[0] * dlog);
        for (unsigned int i = 0; i < 3; ++i)
          add(1 + i, gs + d, coef[1 + i] * dlog - dxi_dx_row(i) * F_inv_grad_d);
      }
  }
}

/**
 * The datum of a pointwise AD residual object
 * @tparam slots The number of derivative slots
 * @tparam chained Whether the dual slots are intermediate slots
 * @tparam displaced Whether the instantiation is compiled for the current configuration
 */
template <unsigned int slots, bool chained = false, bool displaced = false>
using ADAssemblyDatum = ADDatumBase<AssemblyDatum, slots, chained, displaced>;

/**
 * The datum of a pointwise AD material
 * @tparam slots The number of derivative slots
 * @tparam chained Whether the dual slots are intermediate slots
 * @tparam displaced Whether the instantiation is compiled for the current configuration
 */
template <unsigned int slots, bool chained = false, bool displaced = false>
using ADMaterialDatum = ADDatumBase<Datum, slots, chained, displaced>;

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
  // A value slot needs no chain rule, so the dual slot carries the seed
  const auto & table = datum.table();
  unsigned int slot;
  if constexpr (ADDatum::chained)
    slot = table.accessorDual(_slot.index());
  else
    slot = _slot.first(table);

  return seededDenseADReal<slots>(_value(datum, qp), slot, _slot.seed(comp));
}

/**
 * Accessor of the quadrature point gradient of a variable as a vector of dense dual numbers. The
 * true gradient slots hold the gradient with respect to the reference position. Slot k of the
 * block holds component k. The accessor pushes it forward with the plain deformation gradient. In
 * the displaced instantiation, the dual slots hold the gradient on the configuration instead. The
 * accessor records that value. The chain rule after the hooks uses it to recover the derivatives
 * with respect to the reference gradient and the displacements. The accessor of a variable with
 * several components reads the component of the datum.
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
  DenseADReal3<slots> result;

  if constexpr (ADDatum::chained)
  {
    auto & chain = datum.chain();
    const Real3 grad = _gradient(datum, qp);
    const auto first = datum.table().accessorDual(_slot.index());

    for (unsigned int k = 0; k < AD_GRADIENT_SLOTS; ++k)
      result(k) = seededDenseADReal<slots>(
          grad(k), first == libMesh::invalid_uint ? libMesh::invalid_uint : first + k, 1);

    // A gradient accessor reads no time derivative, so its seed is one
    KOKKOS_ASSERT(_slot.seed(comp) == 1);

    if (first != libMesh::invalid_uint)
      for (unsigned int k = 0; k < AD_GRADIENT_SLOTS; ++k)
        constexprIndex<slots>(first + k, [&](auto s) { chain.value[s] = grad(k); });

    return result;
  }
  else
  {
    Real3 grad;
    if constexpr (ADDatum::displaced)
      grad = _gradient.reference(datum, qp, comp);
    else
      grad = _gradient(datum, qp);
    const auto first = _slot.first(datum.table());
    const auto seed = _slot.seed(comp);

    for (unsigned int k = 0; k < AD_GRADIENT_SLOTS; ++k)
      result(k) = seededDenseADReal<slots>(
          grad(k), first == libMesh::invalid_uint ? libMesh::invalid_uint : first + k, seed);

    if constexpr (ADDatum::displaced)
      return datum.F_inv(qp).transpose() * result;
    else
      return result;
  }
}

} // namespace Moose::Kokkos
