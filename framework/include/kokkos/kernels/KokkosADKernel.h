//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosKernelBase.h"
#include "KokkosADResidualObject.h"
#include "KokkosADMaterialProperty.h"

namespace Moose::Kokkos
{

/**
 * The base class for a user to derive their own Kokkos kernels whose Jacobians are computed with
 * pointwise automatic differentiation (AD).
 *
 * The residual takes the form of a Kokkos kernel, defined through the precomputeQpResidualValue()
 * and precomputeQpResidualGrad() hooks, of which at least one must be defined:
 *
 * template <typename Derived, typename ADDatum>
 * KOKKOS_FUNCTION DenseADReal<ADDatum::slots>
 * precomputeQpResidualValue(const unsigned int qp, ADDatum & datum) const;
 * template <typename Derived, typename ADDatum>
 * KOKKOS_FUNCTION DenseADReal3<ADDatum::slots>
 * precomputeQpResidualGrad(const unsigned int qp, ADDatum & datum) const;
 *
 * where ADDatum is the AD datum type of the instantiation, whose member ADDatum::slots is the
 * number of derivative slots.
 *
 * The derivative directions of the dual numbers are the quadrature point quantities the kernel
 * reads through its AD accessors: one slot for each value and three for each gradient of a
 * nonlinear variable that the coupling matrix couples to the kernel variable. The derived class
 * declares an upper bound on that number as
 *
 *   static constexpr unsigned int max_ad_slots = ...;
 *
 * and creates its accessors with adCoupledValue(), adCoupledGradient(), adCoupledDot(), or their
 * counterparts on the kernel variable. A pointwise AD material property, read with
 * getKokkosADMaterialProperty(), carries the derivatives with respect to the inputs of its
 * declaring material: those coupled to the kernel variable share the slots of the accessors reading
 * the same quantities and count toward max_ad_slots. An object of several variables has one slot
 * table per variable, so that each variable differentiates with respect to the quantities coupled
 * to it, and the accessors of the kernel variable read the variable of the team. A dependence on
 * the displacements selects the instantiation carrying the displacement slots even on the
 * reference configuration. A residual computed without the Jacobian instantiates the hooks with
 * zero slots, where DenseADReal<0> is Real.
 */
class ADKernel : public KernelBase
{
public:
  static InputParameters validParams();

  /// AD kernels dispatch teams of elements, whose threads share the quadrature point terms of
  /// each element
  static constexpr bool uses_team_dispatch = true;

  /**
   * Kokkos function tag of the residual and Jacobian, whose dual numbers carry the slots of the
   * AD accessors. The residual alone runs the inherited ResidualLoop, whose hooks are evaluated
   * with plain reals.
   */
  struct ResidualAndJacobianLoop
  {
  };
  /**
   * Kokkos function tag of the residual and Jacobian when a displacement component is seeded,
   * whose dual numbers also carry the displacement slots
   */
  struct DisplacementSeededLoop
  {
  };

  /**
   * Constructor
   */
  ADKernel(const InputParameters & parameters);

  virtual void initialSetup() override;
  virtual void computeResidual() override;
  virtual void computeJacobian() override;
  virtual void computeResidualAndJacobian() override;

  /**
   * The team operation called by Kokkos for each team of elements when the Jacobian is
   * computed
   */
  template <typename Derived, bool displaced>
  KOKKOS_FUNCTION void
  operator()(DeformationLoop<ResidualAndJacobianLoop, displaced>,
             const TeamMember<DeformationLoop<ResidualAndJacobianLoop, displaced>> & team,
             const Derived & kernel) const;
  /**
   * The team operation called by Kokkos for each team of elements when the Jacobian is
   * computed and a displacement component is seeded
   */
  template <typename Derived, bool displaced>
  KOKKOS_FUNCTION void
  operator()(DeformationLoop<DisplacementSeededLoop, displaced>,
             const TeamMember<DeformationLoop<DisplacementSeededLoop, displaced>> & team,
             const Derived & kernel) const;
  /**
   * The team operation called by Kokkos for each team when only the residual is computed
   */
  template <typename Derived, bool displaced>
  KOKKOS_FUNCTION void
  operator()(DeformationLoop<ResidualLoop, displaced>,
             const TeamMember<DeformationLoop<ResidualLoop, displaced>> & team,
             const Derived & kernel) const;

  /**
   * Get the slot tables of the AD accessors of the components of the residual variable
   */
  const ADSlotTables & adSlotTables() const { return _ad_slots; }

protected:
  /**
   * Create AD accessors of a coupled variable or of the kernel variable
   */
  ///@{
  ADVariableValue adCoupledValue(const std::string & var_name, unsigned int comp = 0);
  ADVariableGradient adCoupledGradient(const std::string & var_name, unsigned int comp = 0);
  ADVariableValue adCoupledDot(const std::string & var_name, unsigned int comp = 0);
  ADVariableValue adValue();
  ADVariableGradient adGradient();
  ADVariableValue adDot();
  ///@}

  /**
   * Get a pointwise AD material property declared by a Kokkos AD material
   * @tparam T The property data type
   * @param name The property name or the parameter name containing the property name
   * @returns The reader of the property
   */
  template <typename T>
  ADMaterialPropertyReader getKokkosADMaterialProperty(const std::string & name);

private:
  /**
   * Dispatch the residual and Jacobian computation
   */
  void dispatch();

  /// Registration of the AD accessors created during construction
  ADSlotSetup _ad_setup;
  /// Slot tables of the AD accessors of the components of the residual variable
  ADSlotTables _ad_slots;
  /// Number of derivative slots declared by the derived class
  unsigned int _max_ad_slots = 0;
  /// Whether the residual is being computed
  bool _computing_residual = false;
  /// Whether the Jacobian is being computed
  bool _computing_jacobian = false;
};

inline ADVariableValue
ADKernel::adCoupledValue(const std::string & var_name, const unsigned int comp)
{
  ADVariableValue value(kokkosCoupledValue(var_name, comp));
  value.setRegistration(_ad_setup.add(value.variable(), false));
  return value;
}

inline ADVariableGradient
ADKernel::adCoupledGradient(const std::string & var_name, const unsigned int comp)
{
  ADVariableGradient gradient(kokkosCoupledGradient(var_name, comp));
  gradient.setRegistration(_ad_setup.add(gradient.variable(), true));
  return gradient;
}

inline ADVariableValue
ADKernel::adCoupledDot(const std::string & var_name, const unsigned int comp)
{
  ADVariableValue value(kokkosCoupledDot(var_name, comp));
  value.setRegistration(_ad_setup.add(value.variable(), false));
  return value;
}

inline ADVariableValue
ADKernel::adValue()
{
  ADVariableValue value{VariableValue(_vars)};
  value.setRegistration(_ad_setup.add(value.variable(), false));
  return value;
}

inline ADVariableGradient
ADKernel::adGradient()
{
  ADVariableGradient gradient{VariableGradient(_vars)};
  gradient.setRegistration(_ad_setup.add(gradient.variable(), true));
  return gradient;
}

inline ADVariableValue
ADKernel::adDot()
{
  ADVariableValue value{VariableValue(_vars, Moose::SOLUTION_DOT_TAG)};
  value.setRegistration(_ad_setup.add(value.variable(), false));
  return value;
}

template <typename T>
ADMaterialPropertyReader
ADKernel::getKokkosADMaterialProperty(const std::string & name)
{
  static_assert(std::is_same_v<T, Real>, "Kokkos AD material properties are of type Real.");

  const auto prop_name = getMaterialPropertyName(name);
  if (Real value; MooseUtils::parsesToReal(prop_name, &value))
    return ADMaterialPropertyReader(value);

  ADMaterialPropertyReader reader(
      getKokkosMaterialPropertyByName<Real>(prop_name),
      getKokkosMaterialPropertyByName<Real, 1>(adDerivativesPropertyName(prop_name)));
  reader.setRegistration(_ad_setup.addProperty(reader.derivatives().adInputs()));
  return reader;
}

template <typename Derived, bool displaced>
KOKKOS_FUNCTION void
ADKernel::operator()(DeformationLoop<ResidualAndJacobianLoop, displaced>,
                     const TeamMember<DeformationLoop<ResidualAndJacobianLoop, displaced>> & team,
                     const Derived & kernel) const
{
  const ADElemThreads elem_threads(team, _ad_layout, numKokkosBlockElements());
  const auto elem = kokkosBlockElementID(elem_threads.item());
  const auto comp = elem_threads.comp();
  const ADSlotTable table(_ad_slots, comp);

  using ADDatum = ADAssemblyDatum<Derived::max_ad_slots, false, displaced>;
  ADDatum datum(table,
                elem,
                static_cast<unsigned int>(libMesh::invalid_uint),
                kokkosAssembly(),
                kokkosSystems(),
                _kokkos_var,
                _kokkos_var.var(comp),
                _deformation,
                std::bool_constant<displaced>{},
                comp);

  assembleADTerms(
      kernel, team, elem_threads, datum, table, _computing_residual, _computing_jacobian);
}

template <typename Derived, bool displaced>
KOKKOS_FUNCTION void
ADKernel::operator()(DeformationLoop<DisplacementSeededLoop, displaced>,
                     const TeamMember<DeformationLoop<DisplacementSeededLoop, displaced>> & team,
                     const Derived & kernel) const
{
  const ADElemThreads elem_threads(team, _ad_layout, numKokkosBlockElements());
  const auto elem = kokkosBlockElementID(elem_threads.item());
  const auto comp = elem_threads.comp();
  const ADSlotTable table(_ad_slots, comp);

  // The datum holds the chain record of the intermediate slots at one quadrature point
  using ADDatum = ADAssemblyDatum<ad_displaced_slots<Derived>, true, displaced>;
  ADDatum datum(table,
                elem,
                static_cast<unsigned int>(libMesh::invalid_uint),
                kokkosAssembly(),
                kokkosSystems(),
                _kokkos_var,
                _kokkos_var.var(comp),
                _deformation,
                std::bool_constant<displaced>{},
                comp);

  assembleADTerms(
      kernel, team, elem_threads, datum, table, _computing_residual, _computing_jacobian);
}

template <typename Derived, bool displaced>
KOKKOS_FUNCTION void
ADKernel::operator()(DeformationLoop<ResidualLoop, displaced>,
                     const TeamMember<DeformationLoop<ResidualLoop, displaced>> & team,
                     const Derived & kernel) const
{
  const ADElemThreads elem_threads(team, _ad_layout, numKokkosBlockElements());
  const auto elem = kokkosBlockElementID(elem_threads.item());
  const auto comp = elem_threads.comp();
  const ADSlotTable table(_ad_slots, comp);

  using ADDatum = ADAssemblyDatum<0, false, displaced>;
  ADDatum datum(table,
                elem,
                static_cast<unsigned int>(libMesh::invalid_uint),
                kokkosAssembly(),
                kokkosSystems(),
                _kokkos_var,
                _kokkos_var.var(comp),
                _deformation,
                std::bool_constant<displaced>{},
                comp);

  assembleADTerms(kernel, team, elem_threads, datum, table, true, false);
}

} // namespace Moose::Kokkos
