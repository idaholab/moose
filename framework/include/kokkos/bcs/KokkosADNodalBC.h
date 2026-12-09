//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosNodalBCBase.h"
#include "KokkosADResidualObject.h"

namespace Moose::Kokkos
{

/**
 * The base class for a user to derive their own Kokkos nodal boundary conditions whose Jacobians
 * are computed with pointwise automatic differentiation (AD).
 *
 * The derived class defines
 *
 * template <typename Derived, typename ADDatum>
 * KOKKOS_FUNCTION DenseADReal<ADDatum::slots>
 * computeQpResidual(const unsigned int qp, ADDatum & datum) const;
 *
 * where qp is a dummy quadrature point index that is always 0, and ADDatum is the AD datum type,
 * whose member ADDatum::slots is the number of derivative slots. The derivative directions of the
 * residual are the nodal values the BC reads through its AD accessors, one slot per nonlinear
 * variable that the coupling matrix couples to the BC variable. The derived class declares an upper
 * bound on their number as
 *
 *   static constexpr unsigned int max_ad_slots = ...;
 *
 * A BC of several variables has one slot table per variable, and the accessors of the BC variable
 * read the variable of the thread.
 *
 * Note that computeQpJacobian() and computeQpOffDiagJacobian() are unused for AD nodal boundary
 * conditions.
 */
class ADNodalBC : public NodalBCBase
{
public:
  static InputParameters validParams();

  /**
   * Constructor
   */
  ADNodalBC(const InputParameters & parameters);

  virtual void initialSetup() override;
  virtual void computeResidual() override;
  virtual void computeJacobian() override;
  virtual void computeResidualAndJacobian() override;

  /**
   * The parallel computation entry function called by Kokkos for each component of the BC variable
   * and boundary node
   */
  template <typename Derived, bool displaced>
  KOKKOS_FUNCTION void operator()(DeformationLoop<ResidualLoop, displaced>,
                                  const ThreadID tid,
                                  const Derived & bc) const;

protected:
  /**
   * Create an AD accessor of the nodal value of a coupled variable or of the BC variable
   */
  ///@{
  ADVariableValue adCoupledNodalValue(const std::string & var_name, unsigned int comp = 0);
  ADVariableValue adNodalValue();
  ///@}

private:
  /**
   * Dispatch the residual and Jacobian computation
   */
  void dispatch();

  /// Registration of the AD accessors created during construction
  ADSlotSetup _ad_setup;
  /// Slot tables of the AD accessors of the components of the BC variable
  ADSlotTables _ad_slots;
  /// Whether the residual is being computed
  bool _computing_residual = false;
  /// Whether the Jacobian is being computed
  bool _computing_jacobian = false;
};

inline ADVariableValue
ADNodalBC::adCoupledNodalValue(const std::string & var_name, const unsigned int comp)
{
  ADVariableValue value(kokkosCoupledNodalValue(var_name, comp));
  value.setRegistration(_ad_setup.add(value.variable(), false));
  return value;
}

inline ADVariableValue
ADNodalBC::adNodalValue()
{
  ADVariableValue value{VariableValue(_vars, Moose::SOLUTION_TAG, true)};
  value.setRegistration(_ad_setup.add(value.variable(), false));
  return value;
}

template <typename Derived, bool displaced>
KOKKOS_FUNCTION void
ADNodalBC::operator()(DeformationLoop<ResidualLoop, displaced>,
                      const ThreadID tid,
                      const Derived & bc) const
{
  auto comp = _thread(tid, 0);
  auto node = kokkosBoundaryNodeID(_thread(tid, 1));
  auto & sys = kokkosSystem(_kokkos_var.sys(comp));

  if (!sys.isNodalDefined(node, _kokkos_var.var(comp)))
    return;

  const ADSlotTable table(_ad_slots, comp);
  ADAssemblyDatum<Derived::max_ad_slots> datum(table,
                                               node,
                                               kokkosAssembly(),
                                               kokkosSystems(),
                                               _kokkos_var,
                                               _kokkos_var.var(comp),
                                               _deformation,
                                               std::bool_constant<displaced>{},
                                               comp);

  const auto local_re = bc.template computeQpResidual<Derived>(0, datum);

  if (_computing_residual)
    accumulateTaggedNodalResidual(false, denseADValue(local_re), node, comp);

  if (_computing_jacobian)
  {
    // The BC replaces the row of the residual variable: the first column sets the row and the rest
    // add to it. A residual without derivatives still sets an empty row.
    if (table.numBlocks() == 0)
      accumulateTaggedNodalMatrix(false, 0, node, _kokkos_var.var(comp), comp);

    for (unsigned int b = 0; b < table.numBlocks(); ++b)
    {
      const auto & block = table.block(b);
      accumulateTaggedNodalMatrix(
          b != 0, denseADDerivative(local_re, block.first), node, block.var, comp);
    }
  }
}

} // namespace Moose::Kokkos
