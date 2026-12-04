//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosMaterial.h"
#include "KokkosADResidualObject.h"
#include "KokkosADMaterialProperty.h"

namespace Moose::Kokkos
{

/**
 * The base class for a user to derive their own Kokkos materials whose properties are computed
 * with pointwise automatic differentiation (AD).
 *
 * The properties are computed by the computeQpProperties() hook, whose dual numbers carry the
 * derivatives with respect to the quadrature point quantities the material reads through its AD
 * accessors:
 *
 * template <typename Derived, typename ADDatum>
 * KOKKOS_FUNCTION void computeQpProperties(const unsigned int qp, ADDatum & datum) const;
 *
 * where ADDatum is the AD datum type of the instantiation, whose member ADDatum::slots is the
 * number of derivative slots.
 *
 * The derivative directions are those of an AD residual object: one slot for each value and three
 * for each reference gradient of a nonlinear variable at its current state, followed on the
 * current configuration by the displacement slots. The derived class declares an upper bound on
 * the number of accessor slots as
 *
 *   static constexpr unsigned int max_ad_slots = ...;
 *
 * and creates its accessors with adCoupledValue() and adCoupledGradient(). A pointwise AD material
 * property declared by another AD material, read with getKokkosADMaterialProperty(), carries the
 * derivatives with respect to the inputs of its own material, which share the slots of the
 * accessors reading the same quantities and count toward max_ad_slots. A dependence on the
 * displacements adds the displacement slots, even on the reference configuration.
 *
 * The slots of AD materials are resolved before the properties are allocated, in an order in which
 * every material comes after the declarers of the AD properties it reads, so that the stored
 * derivatives of a property compose through any number of materials.
 */
class ADMaterial : public Material
{
public:
  static InputParameters validParams();

  ADMaterial(const InputParameters & parameters);

  /**
   * Assign the slots of this material and fix the number of stored derivatives of the AD
   * properties it declares, before the properties are allocated. The declarers of the AD properties
   * this material reads are resolved first.
   */
  void resolveADSlots();

  /**
   * The parallel computation entry functions called by Kokkos, which evaluate the properties with
   * the dual numbers of the configuration of the material
   */
  ///@{
  using Material::operator();
  template <typename Derived>
  KOKKOS_FUNCTION void
  operator()(ElementCompute, const ThreadID tid, const Derived & material) const;
  template <typename Derived>
  KOKKOS_FUNCTION void operator()(SideCompute, const ThreadID tid, const Derived & material) const;
  template <typename Derived>
  KOKKOS_FUNCTION void
  operator()(NeighborCompute, const ThreadID tid, const Derived & material) const;
  ///@}

protected:
  /**
   * Declare a pointwise AD material property, which stores the value and the derivatives with
   * respect to the slots of this material
   * @tparam T The property data type
   * @param name The property name or the parameter name containing the property name
   * @param inputs The AD accessors of the quantities the property depends on, and the readers of
   * the AD properties it depends on through all of their inputs, which size its stored
   * derivatives; when empty, the property stores the derivatives with respect to every slot of this
   * material. The displacement slots are always stored when this material carries them. Debug
   * builds abort when a derivative with respect to a quantity outside the list is nonzero.
   * @returns The AD material property
   */
  template <typename T>
  ADMaterialProperty<T> declareKokkosADProperty(const std::string & name,
                                                const std::vector<ADPropertyInput> & inputs = {});

  /**
   * Create AD accessors of a coupled variable
   */
  ///@{
  ADVariableValue adCoupledValue(const std::string & var_name, unsigned int comp = 0);
  ADVariableGradient adCoupledGradient(const std::string & var_name, unsigned int comp = 0);
  ///@}

  /**
   * Get a pointwise AD material property declared by another Kokkos AD material
   * @tparam T The property data type
   * @param name The property name or the parameter name containing the property name
   * @returns The reader of the property
   */
  template <typename T>
  ADMaterialPropertyReader getKokkosADMaterialProperty(const std::string & name);

private:
  /**
   * Get the AD materials declaring the AD properties this material reads
   */
  std::set<const ADMaterial *> adPropertyDeclarers() const;
  /**
   * Evaluate the properties at the quadrature points of an element or side
   * @tparam chained Whether the instantiation carries the displacement derivatives. Its dual slots
   * then hold intermediate quantities, which the chain rule maps to the true slots.
   * @tparam displaced Whether the material is posed on the current configuration
   * @param elem The contiguous element ID
   * @param side The side index, or libMesh::invalid_uint for the element
   * @param material The material of the final derived type
   */
  template <typename Derived, bool chained, bool displaced>
  KOKKOS_FUNCTION void computeADProperties(const ContiguousElementID elem,
                                           const unsigned int side,
                                           const Derived & material) const;
  /**
   * Evaluate the properties with the instantiation matching the configuration of the material
   * @param elem The contiguous element ID
   * @param side The side index, or libMesh::invalid_uint for the element
   * @param material The material of the final derived type
   */
  template <typename Derived>
  KOKKOS_FUNCTION void dispatchADProperties(const ContiguousElementID elem,
                                            const unsigned int side,
                                            const Derived & material) const;

  /// Registration of the AD accessors created during construction
  ADSlotSetup _ad_setup;
  /// Slot table of the AD accessors and of the AD properties this material reads
  ADSlotTables _ad_slots;
  /// Whether the slots are resolved
  bool _ad_slots_resolved = false;
  /// Whether the slots are being resolved, to detect cyclic dependencies
  bool _ad_slots_resolving = false;
  /// Derivatives of the AD properties this material reads, whose records name their declarers
  std::vector<MaterialProperty<Real, 1>> _ad_read_derivatives;
  /// A declared AD property
  struct ADPropertyDeclaration
  {
    /// Name of the property holding the derivatives
    std::string derivatives_name;
    /// Inputs listed in the declaration, empty when the property stores every slot
    std::vector<ADPropertyInput> inputs;
    /// Storage index of the derivative with respect to each slot, shared with the property
    Array<unsigned int> map;
  };

  /// Declared AD properties
  std::vector<ADPropertyDeclaration> _ad_properties;
};

template <typename T>
ADMaterialProperty<T>
ADMaterial::declareKokkosADProperty(const std::string & name,
                                    const std::vector<ADPropertyInput> & inputs)
{
  std::string prop_name = name;
  if (_pars.have_parameter<MaterialPropertyName>(name))
    prop_name = _pars.get<MaterialPropertyName>(name);

  auto & declaration = _ad_properties.emplace_back();
  declaration.derivatives_name = adDerivativesPropertyName(prop_name);
  declaration.inputs = inputs;
  // Every true slot, including the displacement slots, has a storage index, whose values and the
  // number of stored derivatives are fixed when the slots are resolved
  declaration.map.create(DispatcherRegistry::getProperty("max_ad_slots", type()) +
                         AD_DISPLACEMENT_SLOTS);

  return ADMaterialProperty<T>(declareKokkosPropertyByName<T>(prop_name),
                               declareKokkosPropertyByName<T, 1>(declaration.derivatives_name, {0}),
                               declaration.map);
}

template <typename T>
ADMaterialPropertyReader
ADMaterial::getKokkosADMaterialProperty(const std::string & name)
{
  static_assert(std::is_same_v<T, Real>, "Kokkos AD material properties are of type Real.");

  const auto prop_name = getMaterialPropertyName(name);
  if (Real value; MooseUtils::parsesToReal(prop_name, &value))
    return ADMaterialPropertyReader(value);

  ADMaterialPropertyReader reader(
      getKokkosMaterialPropertyByName<Real>(prop_name),
      getKokkosMaterialPropertyByName<Real, 1>(adDerivativesPropertyName(prop_name)));
  reader.setRegistration(_ad_setup.addProperty(reader.derivatives().adInputs()));
  _ad_read_derivatives.push_back(reader.derivatives());
  return reader;
}

inline ADVariableValue
ADMaterial::adCoupledValue(const std::string & var_name, const unsigned int comp)
{
  ADVariableValue value(kokkosCoupledValue(var_name, comp));
  value.setRegistration(_ad_setup.add(value.variable(), false));
  return value;
}

inline ADVariableGradient
ADMaterial::adCoupledGradient(const std::string & var_name, const unsigned int comp)
{
  ADVariableGradient gradient(kokkosCoupledGradient(var_name, comp));
  gradient.setRegistration(_ad_setup.add(gradient.variable(), true));
  return gradient;
}

template <typename Derived, bool chained, bool displaced>
KOKKOS_FUNCTION void
ADMaterial::computeADProperties(const ContiguousElementID elem,
                                const unsigned int side,
                                const Derived & material) const
{
  // The chained datum holds the chain record of the intermediate slots at one quadrature point
  using ADDatum = ADMaterialDatum<chained ? ad_displaced_slots<Derived> : Derived::max_ad_slots,
                                  chained,
                                  displaced>;
  const ADSlotTable table(_ad_slots, 0);

  ADDatum ad_datum(table,
                   elem,
                   side,
                   kokkosAssembly(),
                   kokkosSystems(),
                   _deformation,
                   std::bool_constant<displaced>{});

  const unsigned int num_qps =
      _constant_option == PropertyConstantOption::NONE ? ad_datum.n_qps() : 1;

  for (unsigned int qp = 0; qp < num_qps; ++qp)
  {
    if constexpr (chained)
      ad_datum.chain() = ADChainRecord<ADDatum::slots>{};

    material.template computeQpProperties<Derived, ADDatum>(qp, ad_datum);
  }
}

template <typename Derived>
KOKKOS_FUNCTION void
ADMaterial::dispatchADProperties(const ContiguousElementID elem,
                                 const unsigned int side,
                                 const Derived & material) const
{
  // A material that carries displacement slots, because it is posed on the current configuration
  // or reads a property that depends on the displacements, evaluates the chained instantiation
  const bool chained = _ad_slots.hasDisplacements();

  if (_deformation.displaced())
  {
    if (chained)
      computeADProperties<Derived, true, true>(elem, side, material);
    else
      computeADProperties<Derived, false, true>(elem, side, material);
  }
  else if (chained)
    computeADProperties<Derived, true, false>(elem, side, material);
  else
    computeADProperties<Derived, false, false>(elem, side, material);
}

template <typename Derived>
KOKKOS_FUNCTION void
ADMaterial::operator()(ElementCompute, const ThreadID tid, const Derived & material) const
{
  // When constant option is subdomain, elem is an arbitrary element in each subdomain, and thus
  // datum is invalid
  auto elem = kokkosElementID(tid);

  dispatchADProperties(elem, libMesh::invalid_uint, material);
}

template <typename Derived>
KOKKOS_FUNCTION void
ADMaterial::operator()(SideCompute, const ThreadID tid, const Derived & material) const
{
  auto [elem, side] = kokkosElementSideID(tid);

  dispatchADProperties(elem, side, material);
}

template <typename Derived>
KOKKOS_FUNCTION void
ADMaterial::operator()(NeighborCompute, const ThreadID tid, const Derived & material) const
{
  auto [elem, side] = kokkosElementSideID(tid);

  dispatchADProperties(elem, side, material);
}

} // namespace Moose::Kokkos
