# Kokkos BCs System

!if! function=hasCapability('kokkos')

Before reading this documentation, consider reading the following materials first for a better understanding of this documentation:

- [BCs System](syntax/BCs/index.md) to understand the MOOSE boundary condition system,
- [Getting Started with Kokkos-MOOSE](syntax/Kokkos/index.md) to understand the programming practices for Kokkos-MOOSE,
- [Kokkos Kernels System](syntax/KokkosKernels/index.md) to understand the common design pattern of objects in Kokkos-MOOSE.

The basic design pattern of Kokkos-MOOSE kernels described in [Kokkos Kernels System](syntax/KokkosKernels/index.md) applies to the boundary conditions as well.
You can create your own integrated and nodal boundary conditions by subclassing `Moose::Kokkos::IntegratedBC` and `Moose::Kokkos::NodalBC`, respectively, and following the same pattern with kernels including registering your boundary conditions with `registerKokkosResidualObject()`.
[Automatic differentiation (AD)](automatic_differentiation/index.md) versions of boundary conditions are also available and can be derived and registered in an analogous manner with the [AD kernels](syntax/KokkosKernels/index.md#kokkos_ad_kernel).

Integrated boundary conditions have identical interfaces with kernels, so they will not be explained here in detail.
See the following source codes of `KokkosConvectiveFluxBC` for an example of an integrated boundary condition:

!listing test/include/kokkos/bcs/KokkosConvectiveFluxBC.h id=kokkos-convective-flux-bc-header
         caption=The `KokkosConvectiveFluxBC` header file.

!listing test/src/kokkos/bcs/KokkosConvectiveFluxBC.K id=kokkos-convective-flux-bc-source language=cpp
         caption=The `KokkosConvectiveFluxBC` source file.

On the other hand, nodal boundary conditions have slightly different interfaces.
The hook methods for a nodal boundary condition have the following signatures:

```cpp
template <typename Derived>
KOKKOS_FUNCTION Real computeQpResidual(const unsigned int qp, AssemblyDatum & datum) const;
template <typename Derived>
KOKKOS_FUNCTION Real computeQpJacobian(const unsigned int qp, AssemblyDatum & datum) const;
template <typename Derived>
KOKKOS_FUNCTION Real computeQpOffDiagJacobian(const unsigned int jvar,
                                              const unsigned int qp,
                                              AssemblyDatum & datum) const;
```

The test and trial function indices, `i` and `j`, are no longer passed as arguments.
`qp` corresponds to the dummy `_qp` index in the original MOOSE and is always zero.
To keep the consistency between interfaces, however, it is still passed as an argument and used for getting solution values.
`_current_node`, which is a pointer to the current libMesh node object, does not have a direct replacement.
Instead, the node index can be queried by `datum.node()` and used to retrieve mesh data from the Kokkos mesh object.
The node coordinate can also be obtained by `datum.q_point(qp)`.
As a result, the following residual function:

```cpp
Real
DirichletBCBase::computeQpResidual()
{
  return _u[_qp] - computeQpValue();
}
```

becomes the following:

```cpp
template <typename Derived>
KOKKOS_FUNCTION Real
DirichletBCBase::computeQpResidual(const unsigned int qp, AssemblyDatum & datum) const
{
  auto bc = static_cast<const Derived *>(this);

  return _u(datum, qp) - bc->template computeValue<Derived>(qp, datum);
}
```

Also note here the static implementation of `computeValue` which is originally a virtual function.
In AD Dirichlet boundary conditions, `computeValue()` returns a dual number, so a boundary value that depends on other variables contributes the derivatives of that dependence to the Jacobian.
AD nodal boundary conditions derive from `Moose::Kokkos::ADNodalBC` and read nodal values through the accessors created by `adNodalValue()` and `adCoupledNodalValue()`, with one derivative direction per coupled nodal value.
An AD nodal boundary condition declares the number of directions it reads as `max_ad_slots` and defines one hook, which returns a dual number:

```cpp
static constexpr unsigned int max_ad_slots = ...;

template <typename Derived, typename ADDatum>
KOKKOS_FUNCTION Moose::Kokkos::DenseADReal<ADDatum::slots>
computeQpResidual(const unsigned int qp, ADDatum & datum) const;
```

The Jacobian row is assembled from the derivatives of the residual, so no Jacobian hooks are defined.

See the following source codes of `KokkosMatchedValueBC` for another example of a nodal boundary condition:

!listing framework/include/kokkos/bcs/KokkosMatchedValueBC.h id=kokkos-matched-header
         caption=The `KokkosMatchedValueBC` header file.

!listing framework/src/kokkos/bcs/KokkosMatchedValueBC.K id=kokkos-matched-source language=cpp
         caption=The `KokkosMatchedValueBC` source file.

!syntax list /BCs objects=True actions=False subsystems=False

!if-end!

!else
!include kokkos/kokkos_warning.md
