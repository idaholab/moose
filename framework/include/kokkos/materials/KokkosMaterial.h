//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosDeformation.h"

// initQpStatefulProperties() and computeQpProperties() are intentionally hidden
// but some compilers generate ugly warnings

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Woverloaded-virtual"
#elif defined(__GNUC__) || defined(__GNUG__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Woverloaded-virtual"
#endif

#include "KokkosMaterialBase.h"
#include "KokkosDatum.h"

#include "Coupleable.h"
#include "MaterialPropertyInterface.h"

namespace Moose::Kokkos
{

/**
 * The base class for a user to derive their own Kokkos materials.
 *
 * The user should define initQpStatefulProperties() and computeQpProperties() as inlined public
 * methods in their derived class (not virtual override). The signature of computeQpProperties()
 * expected to be defined in the derived class is as follows:
 *
 * @tparam Derived The object type
 * @param qp The local quadrature point index
 * @param datum The Datum object of the current thread
 *
 * template <typename Derived>
 * KOKKOS_FUNCTION void computeQpProperties(const unsigned int qp, Datum & datum) const;
 *
 * The signature of initQpStatefulProperties() can be found in the code below, and its definition in
 * the derived class is optional. If it is defined in the derived class, it will hide the default
 * definition in the base class.
 */
class Material : public MaterialBase, public Coupleable, public MaterialPropertyInterface
{
public:
  static InputParameters validParams();

  /// Whether this material computes pointwise AD properties, whose property loops are compiled with
  /// and without the displacement derivatives
  static constexpr bool uses_ad_properties = false;

  /**
   * Constructor
   */
  Material(const InputParameters & parameters);

  /**
   * Copy constructor for parallel dispatch
   */
  Material(const Material & object);

  /**
   * Dispatch stateful material property initialization
   */
  virtual void initStatefulProperties(unsigned int) override;
  /**
   * Dispatch material property evaluation
   */
  virtual void computeProperties() override;

  /**
   * Default methods to prevent compile errors even when these methods were not defined in the
   * derived class
   */
  ///@{
  /**
   * Initialize stateful material properties on a quadrature point
   * @tparam Derived The object type
   * @param qp The local quadrature point index
   * @param datum The Datum object of the current thread
   */
  template <typename Derived>
  KOKKOS_FUNCTION void initQpStatefulProperties(const unsigned int /* qp */,
                                                Datum & /* datum */) const
  {
    ::Kokkos::abort(
        "Default initQpStatefulProperties() should never be called. Make sure you properly "
        "redefined this method in your class without typos.");
  }
  ///@}

  /**
   * Functions used to check if users have overriden the hook methods, whose calculations can be
   * skipped when not overriden
   * @returns The function pointer of the default hook method
   */
  ///@{
  template <typename Derived>
  static auto defaultInitStateful()
  {
    return &Material::initQpStatefulProperties<Derived>;
  }
  ///@}

  /**
   * The parallel computation entry functions called by Kokkos
   */
  ///@{
  template <typename Derived, bool displaced>
  KOKKOS_FUNCTION void operator()(DeformationLoop<ElementInit, displaced>,
                                  const ThreadID tid,
                                  const Derived & material) const;
  template <typename Derived, bool displaced>
  KOKKOS_FUNCTION void operator()(DeformationLoop<SideInit, displaced>,
                                  const ThreadID tid,
                                  const Derived & material) const;
  template <typename Derived, bool displaced>
  KOKKOS_FUNCTION void operator()(DeformationLoop<NeighborInit, displaced>,
                                  const ThreadID tid,
                                  const Derived & material) const;
  template <typename Derived, bool displaced>
  KOKKOS_FUNCTION void operator()(DeformationLoop<ElementCompute, displaced>,
                                  const ThreadID tid,
                                  const Derived & material) const;
  template <typename Derived, bool displaced>
  KOKKOS_FUNCTION void operator()(DeformationLoop<SideCompute, displaced>,
                                  const ThreadID tid,
                                  const Derived & material) const;
  template <typename Derived, bool displaced>
  KOKKOS_FUNCTION void operator()(DeformationLoop<NeighborCompute, displaced>,
                                  const ThreadID tid,
                                  const Derived & material) const;
  ///@}

protected:
  /**
   * Override of the MaterialPropertyInterface function to perform additional checks and add
   * dependencies
   */
  void getKokkosMaterialPropertyHook(const std::string & prop_name_in,
                                     const unsigned int state) override final;

  virtual void checkMaterialProperty(const std::string & name, const unsigned int state) override
  {
    // Avoid performing duplicate checks for triple block/face/neighbor materials
    if (boundaryRestricted() || !_bnd)
      MaterialPropertyInterface::checkMaterialProperty(name, state);
  }

  virtual bool isBoundaryMaterial() const override { return _bnd; }

  virtual const std::unordered_set<unsigned int> & getMatPropDependencies() const override
  {
    return MaterialPropertyInterface::getMatPropDependencies();
  }

  virtual const MaterialData & materialData() const override { return _material_data; }
  virtual MaterialData & materialData() override { return _material_data; }
  virtual MaterialDataType materialDataType() override { return _material_data_type; }

  /**
   * Build the dispatcher of a property loop compiled for the deformation of this material
   * @tparam Compute The function tag of the property loop
   * @returns The dispatcher
   */
  template <typename Compute>
  std::unique_ptr<DispatcherBase> buildDeformationDispatcher()
  {
    return DispatcherRegistry::buildDeformation<Compute>(this, type(), _deformation.displaced());
  }
  /**
   * Build the dispatcher of the property loop of the faces or elements of this material
   * @param data_type The material data type selecting the loop
   * @returns The dispatcher
   */
  virtual std::unique_ptr<DispatcherBase> buildComputeDispatcher(MaterialDataType data_type);

  /**
   * Flag whether the material is on faces
   */
  const bool _bnd;
  /**
   * Flag whether the material is on neighbor faces
   */
  const bool _neighbor;

  /**
   * Deformation that poses the properties
   */
  const Deformation _deformation;

private:
  /**
   * Dummy members unused for Kokkos materials
   */
  ///@{
  const QBase * const & _qrule;
  virtual const QBase & qRule() const override { return *_qrule; }
  ///@}
};

template <typename Derived, bool displaced>
KOKKOS_FUNCTION void
Material::operator()(DeformationLoop<ElementInit, displaced>,
                     const ThreadID tid,
                     const Derived & material) const
{
  // When constant option is subdomain, elem is an arbitrary element in each subdomain, and thus
  // datum is invalid
  auto elem = kokkosElementID(tid);

  Datum datum(elem,
              libMesh::invalid_uint,
              kokkosAssembly(),
              kokkosSystems(),
              _deformation,
              std::bool_constant<displaced>{});

  const unsigned int num_qps = _constant_option == PropertyConstantOption::NONE ? datum.n_qps() : 1;

  for (unsigned int qp = 0; qp < num_qps; ++qp)
    material.template initQpStatefulProperties<Derived>(qp, datum);
}

template <typename Derived, bool displaced>
KOKKOS_FUNCTION void
Material::operator()(DeformationLoop<SideInit, displaced>,
                     const ThreadID tid,
                     const Derived & material) const
{
  auto [elem, side] = kokkosElementSideID(tid);

  Datum datum(
      elem, side, kokkosAssembly(), kokkosSystems(), _deformation, std::bool_constant<displaced>{});

  const unsigned int num_qps = _constant_option == PropertyConstantOption::NONE ? datum.n_qps() : 1;

  for (unsigned int qp = 0; qp < num_qps; ++qp)
    material.template initQpStatefulProperties<Derived>(qp, datum);
}

template <typename Derived, bool displaced>
KOKKOS_FUNCTION void
Material::operator()(DeformationLoop<NeighborInit, displaced>,
                     const ThreadID tid,
                     const Derived & material) const
{
  auto [elem, side] = kokkosElementSideID(tid);

  Datum datum(
      elem, side, kokkosAssembly(), kokkosSystems(), _deformation, std::bool_constant<displaced>{});

  const unsigned int num_qps = _constant_option == PropertyConstantOption::NONE ? datum.n_qps() : 1;

  for (unsigned int qp = 0; qp < num_qps; ++qp)
    material.template initQpStatefulProperties<Derived>(qp, datum);
}

template <typename Derived, bool displaced>
KOKKOS_FUNCTION void
Material::operator()(DeformationLoop<ElementCompute, displaced>,
                     const ThreadID tid,
                     const Derived & material) const
{
  // When constant option is subdomain, elem is an arbitrary element in each subdomain, and thus
  // datum is invalid
  auto elem = kokkosElementID(tid);

  Datum datum(elem,
              libMesh::invalid_uint,
              kokkosAssembly(),
              kokkosSystems(),
              _deformation,
              std::bool_constant<displaced>{});

  const unsigned int num_qps = _constant_option == PropertyConstantOption::NONE ? datum.n_qps() : 1;

  for (unsigned int qp = 0; qp < num_qps; ++qp)
    material.template computeQpProperties<Derived>(qp, datum);
}

template <typename Derived, bool displaced>
KOKKOS_FUNCTION void
Material::operator()(DeformationLoop<SideCompute, displaced>,
                     const ThreadID tid,
                     const Derived & material) const
{
  auto [elem, side] = kokkosElementSideID(tid);

  Datum datum(
      elem, side, kokkosAssembly(), kokkosSystems(), _deformation, std::bool_constant<displaced>{});

  const unsigned int num_qps = _constant_option == PropertyConstantOption::NONE ? datum.n_qps() : 1;

  for (unsigned int qp = 0; qp < num_qps; ++qp)
    material.template computeQpProperties<Derived>(qp, datum);
}

template <typename Derived, bool displaced>
KOKKOS_FUNCTION void
Material::operator()(DeformationLoop<NeighborCompute, displaced>,
                     const ThreadID tid,
                     const Derived & material) const
{
  auto [elem, side] = kokkosElementSideID(tid);

  Datum datum(
      elem, side, kokkosAssembly(), kokkosSystems(), _deformation, std::bool_constant<displaced>{});

  const unsigned int num_qps = _constant_option == PropertyConstantOption::NONE ? datum.n_qps() : 1;

  for (unsigned int qp = 0; qp < num_qps; ++qp)
    material.template computeQpProperties<Derived>(qp, datum);
}

} // namespace Moose::Kokkos
