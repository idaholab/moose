//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosNodalBC.h"
#include "KokkosADNodalBC.h"

namespace Moose::Kokkos
{

/**
 * The base Kokkos boundary condition of a Dirichlet type, with residual u - g. The derived class
 * defines the Dirichlet value g through
 *
 * template <typename Derived>
 * KOKKOS_FUNCTION auto computeValue(const unsigned int qp, AssemblyDatum & datum) const;
 *
 * which returns Real for the non-AD BC. The AD BC returns DenseADReal<max_ad_slots>, so that a
 * value coupling other variables contributes its derivatives, and reads the nodal value of its
 * variable through an AD accessor.
 */
template <bool is_ad>
class DirichletBCBaseTempl : public std::conditional_t<is_ad, ADNodalBC, NodalBC>
{
public:
  static InputParameters validParams();

  /**
   * Constructor
   */
  DirichletBCBaseTempl(const InputParameters & parameters);

  /// The AD BC depends on the nodal value of its own variable only
  static constexpr unsigned int max_ad_slots = is_ad ? 1 : 0;

  /**
   * Get whether the value is to be preset
   * @returns Whether the value is to be preset
   */
  virtual bool preset() const override { return _preset; }

  /**
   * Dispatch solution vector preset
   * @param tag The tag associated with the solution vector to be preset
   */
  virtual void presetSolution(TagID tag) override;

  /**
   * Function tag for preset loop
   */
  struct PresetLoop
  {
  };

  /**
   * The preset function called by Kokkos
   */
  template <typename Derived, bool displaced>
  KOKKOS_FUNCTION void operator()(DeformationLoop<PresetLoop, displaced>,
                                  const ThreadID tid,
                                  const Derived & bc) const;

  template <typename Derived, typename DatumType>
  KOKKOS_FUNCTION auto computeQpResidual(const unsigned int qp, DatumType & datum) const;

  using Base = std::conditional_t<is_ad, ADNodalBC, NodalBC>;
  using Base::operator();

protected:
  using Base::_kokkos_var;
  using Base::_thread;
  using Base::_vars;
  using Base::kokkosAssembly;
  using Base::kokkosBoundaryNodeID;
  using Base::kokkosSystem;
  using Base::kokkosSystems;
  using Base::numKokkosBoundaryNodes;

private:
  /// Placeholder for the AD nodal value accessor, which the non-AD BC replaces with _u
  struct NoNodalValue
  {
  };

  /// Create the nodal value accessor of the BC variable
  auto makeNodalValue();

  /**
   * Flag whether the value is to be preset
   */
  const bool _preset;
  /**
   * Tag associated with the solution vector to be preset
   */
  TagID _solution_tag;

  /// Nodal value of the BC variable, with its derivative, read by the AD BC
  const std::conditional_t<is_ad, ADVariableValue, NoNodalValue> _nodal_value;
};

template <bool is_ad>
auto
DirichletBCBaseTempl<is_ad>::makeNodalValue()
{
  if constexpr (is_ad)
    return this->adNodalValue();
  else
    return NoNodalValue();
}

template <bool is_ad>
template <typename Derived, bool displaced>
KOKKOS_FUNCTION void
DirichletBCBaseTempl<is_ad>::operator()(DeformationLoop<PresetLoop, displaced>,
                                        const ThreadID tid,
                                        const Derived & bc) const
{
  auto comp = _thread(tid, 0);
  auto node = kokkosBoundaryNodeID(_thread(tid, 1));
  auto & sys = kokkosSystem(_kokkos_var.sys(comp));
  auto dof = sys.getNodeLocalDofIndex(node, 0, _kokkos_var.var(comp));

  if (dof == libMesh::DofObject::invalid_id)
    return;

  AssemblyDatum datum(node,
                      kokkosAssembly(),
                      kokkosSystems(),
                      _kokkos_var,
                      _kokkos_var.var(comp),
                      this->_deformation,
                      std::bool_constant<displaced>{},
                      comp);

  sys.getVectorDofValue(dof, _solution_tag) =
      denseADValue(bc.template computeValue<Derived>(0, datum));
}

template <bool is_ad>
template <typename Derived, typename DatumType>
KOKKOS_FUNCTION auto
DirichletBCBaseTempl<is_ad>::computeQpResidual(const unsigned int qp, DatumType & datum) const
{
  auto bc = static_cast<const Derived *>(this);

  if constexpr (is_ad)
    return _nodal_value(datum, qp) - bc->template computeValue<Derived>(qp, datum);
  else
    return this->_u(datum, qp) - bc->template computeValue<Derived>(qp, datum);
}

typedef DirichletBCBaseTempl<false> DirichletBCBase;
typedef DirichletBCBaseTempl<true> ADDirichletBCBase;

} // namespace Moose::Kokkos

#define registerKokkosDirichletBC(app, classname)                                                  \
  registerKokkosResidualObject(app, classname);                                                    \
  registerKokkosAdditionalDeformationOperation(classname, PresetLoop)

#define registerKokkosADDirichletBC(app, classname)                                                \
  registerKokkosADResidualObject(app, classname);                                                  \
  registerKokkosAdditionalDeformationOperation(classname, PresetLoop)
