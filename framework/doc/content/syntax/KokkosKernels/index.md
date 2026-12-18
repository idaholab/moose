# Kokkos Kernels System

!if! function=hasCapability('kokkos')

Before reading this documentation, consider reading the following materials first for a better understanding of this documentation:

- [Kernels System](syntax/Kernels/index.md) to understand the MOOSE kernel system,
- [Getting Started with Kokkos-MOOSE](syntax/Kokkos/index.md) to understand the programming practices for Kokkos-MOOSE.

The Kokkos-MOOSE kernels are designed to resemble the original MOOSE kernels as much as possible for easier porting and adaptation.
However, some differences still exist due to the fundamentally different programming paradigm between CPU and GPU.
You can create your own kernel by subclassing `Moose::Kokkos::Kernel` as is done in the original MOOSE by inheriting `Kernel`.
However, your kernel should now be registered with `registerKokkosResidualObject()` instead of `registerMooseObject()`.
Also, the signatures of hook methods are different.
In the original MOOSE, the following virtual functions should or optionally have been overriden:

```cpp
virtual Real computeQpResidual() override;
virtual Real computeQpJacobian() override;
virtual Real computeQpOffDiagJacobian(unsigned int jvar) override;
virtual Real computeQpOffDiagJacobianScalar(unsigned int jvar) override;
```

Indices such as `_i`, `_j`, and `_qp` were made available in those functions as member variables.

A Kokkos-MOOSE kernel instead computes, once per quadrature point, the coefficients that multiply each test function quantity and their derivatives with respect to each trial function quantity.
The base class contracts them with the test and trial functions of every degree of freedom.
The residual and the Jacobian of a kernel take the form

!equation
R_i = \sum_{qp} JxW \left( f_v \psi_i + \mathbf{f}_g \cdot \nabla \psi_i \right),

!equation
K_{ij} = \sum_{qp} JxW \left[ \psi_i \left( \frac{\partial f_v}{\partial u} \phi_j + \frac{\partial f_v}{\partial \nabla u} \cdot \nabla \phi_j \right) + \nabla \psi_i \cdot \left( \frac{\partial \mathbf{f}_g}{\partial u} \phi_j + \frac{\partial \mathbf{f}_g}{\partial \nabla u} \nabla \phi_j \right) \right],

where $f_v$ and $\mathbf{f}_g$ are the coefficients of the test function value and gradient.
Evaluating the coefficients and their derivatives once per quadrature point, independently of the test and trial function indices, is what makes this form efficient on GPU.
The [optimized kernels](syntax/Kernels/index.md#optimized) of traditional MOOSE use the same idea for the test functions.

The hook methods are +*no longer virtual functions*+.
Instead, they are defined in the derived class as +*inlined public*+ methods.
A residual hook is named by the test function quantity its coefficient multiplies.
A Jacobian hook is named by the test function quantity and then the trial function quantity, and it returns the derivative of the coefficient with respect to the trial function quantity:

```cpp
template <typename Derived>
KOKKOS_FUNCTION Real computeQpResidualValue(const unsigned int qp,
                                            AssemblyDatum & datum) const;
template <typename Derived>
KOKKOS_FUNCTION Real3 computeQpResidualGrad(const unsigned int qp,
                                            AssemblyDatum & datum) const;
template <typename Derived>
KOKKOS_FUNCTION Real computeQpJacobianValueValue(const unsigned int qp,
                                                 AssemblyDatum & datum) const;
template <typename Derived>
KOKKOS_FUNCTION Real3 computeQpJacobianValueGrad(const unsigned int qp,
                                                 AssemblyDatum & datum) const;
template <typename Derived>
KOKKOS_FUNCTION Real3 computeQpJacobianGradValue(const unsigned int qp,
                                                 AssemblyDatum & datum) const;
template <typename Derived>
KOKKOS_FUNCTION Real33 computeQpJacobianGradGrad(const unsigned int qp,
                                                 AssemblyDatum & datum) const;
template <typename Derived>
KOKKOS_FUNCTION Real computeQpOffDiagJacobianValueValue(const unsigned int jvar,
                                                        const unsigned int qp,
                                                        AssemblyDatum & datum) const;
template <typename Derived>
KOKKOS_FUNCTION Real computeQpOffDiagJacobianScalarValue(const unsigned int j,
                                                         const unsigned int jvar,
                                                         const unsigned int qp,
                                                         AssemblyDatum & datum) const;
```

For example, `computeQpJacobianGradValue()` returns $\partial \mathbf{f}_g / \partial u$.
The off-diagonal hooks, such as `computeQpOffDiagJacobianValueValue()`, return the derivatives with respect to the coupled variable `jvar`.
The off-diagonal hooks for a coupled variable of the other kind take a leading tag argument: `Moose::Kokkos::VectorTrial` for a vector variable coupled to a standard kernel, and `Moose::Kokkos::StandardTrial` for a standard variable coupled to a vector kernel.
The scalar variable hooks, such as `computeQpOffDiagJacobianScalarValue()`, are named by the test function quantity only, and they return the derivative with respect to DOF `j` of the scalar variable `jvar`.

A hook whose test and trial function quantities have the same type, such as `computeQpJacobianGradGrad()`, may return `Real` to stand for that multiple of the identity.
The base class then applies it at the cost of a scalar product.
A kernel defines the hooks of the terms its weak form contains, and at least one residual hook must be defined.
The base class assembles only the terms whose hooks are defined, so a kernel pays nothing for the terms it does not have.
The base class detects a hook by its name and signature, including the `template <typename Derived>` declaration.
Beware not to misspell the function names or alter their signatures, as such hooks will be silently ignored rather than throw a compile error.
A kernel without any residual hook, or with a hook of the earlier Kokkos-MOOSE interface, fails to compile.

The template argument `Derived` can be used for implementing static polymorphism in a [CRTP-like](syntax/Kokkos/index.md#kokkos_crtp) fashion by statically casting `this` pointer to the derived type and directly calling the derived class methods using the cast pointer.

The indices can no longer be member variables due to the [parallelization](syntax/Kokkos/index.md#kokkos_functor), and therefore they are now passed as function arguments.
`datum` is a temporary object holding element-private data, and `_q_point` is available through `datum` as `datum.q_point(qp)`.
`_current_elem` does not have a direct replacement, as it is a pointer to the current libMesh element object that cannot be accessed on GPU.
However, `datum.elem()` returns an object containing the information of the current element, and it can be used to retrieve mesh data from the Kokkos mesh object available through `kokkosMesh()`.
Note that the mesh data available on GPU is currently very limited and will be continuously enhanced.
Variable and shape objects now use a function call syntax instead of the array indexing syntax and require `datum` as an additional argument to the indices.
Consequently, the following residual and Jacobian functions in `Diffusion`:

```cpp
Real
Diffusion::computeQpResidual()
{
  return _grad_u[_qp] * _grad_test[_i][_qp];
}

Real
Diffusion::computeQpJacobian()
{
  return _grad_phi[_j][_qp] * _grad_test[_i][_qp];
}
```

will look like the following in `KokkosDiffusion`, whose residual coefficient is $\nabla u$ and whose Jacobian block $\partial \nabla u / \partial \nabla u$ is the identity:

```cpp
template <typename Derived>
KOKKOS_FUNCTION Real3
KokkosDiffusion::computeQpResidualGrad(const unsigned int qp, AssemblyDatum & datum) const
{
  return _grad_u(datum, qp);
}

template <typename Derived>
KOKKOS_FUNCTION Real
KokkosDiffusion::computeQpJacobianGradGrad(const unsigned int /* qp */,
                                           AssemblyDatum & /* datum */) const
{
  return 1;
}
```

Kernels on vector variables derive from `Moose::Kokkos::VectorKernel` and use the same hooks with `Real3` and `Real33` coefficients.
Vector kernels also have the `Curl` quantity: a curl-curl term returns its coefficient from `computeQpResidualCurl()` and its derivative from `computeQpJacobianCurlCurl()`.
A Jacobian block of a vector kernel can be a rank-3 or rank-4 tensor, `Moose::Kokkos::Real333` or `Moose::Kokkos::Real3333`.

!alert note
[Every GPU function needs to be inlineable](syntax/Kokkos/index.md#kokkos_execution_space) and thus should be defined in headers.

## Multi-variable Kernels

Kokkos-MOOSE kernels can operate on multiple variables in parallel.
Instead of the `variable` parameter, you can specify the `variables` parameter with arbitrarily many variables you want the kernel to operate on.
In the code, you can obtain which component of the variables you are currently operating on using `datum.comp()`.
This provides additional parallelism over the variables and potentially enhances performance by providing a higher chance of memory coalescence.
The restrictions are that all variables should reside in the same system and have the same finite element shape function family and order.
Also, all variables should have the same number of off-diagonal columns (the number of coupled variables).

Multi-variable kernels can be useful in certain applications where the same kernel applies to multiple variables but using array variables is not desired.
One example is neutronics, where there are multiple flux variables representing different energy groups that use the same kernel.
It is desired to keep the flux variable of each group as separate standard variables, so that they can be individually coupled to other objects.
Using an array variable here makes it cumbersome to access the flux solution of each group.

!alert note
All other Kokkos-MOOSE residual objects such as [BCs](syntax/KokkosBCs/index.md) and [NodalKernels](syntax/KokkosNodalKernels/index.md), including those using automatic differentiation (AD), also support operating on multiple variables with the same restrictions.
Vector variable objects currently support only a single variable.

## Time Derivative Kernels

[Like the original MOOSE](syntax/Kernels/index.md#time-derivative), you can create a time-derivative kernel by subclassing `Moose::Kokkos::TimeKernel`, which also provides `_u_dot` and `_du_dot_du`.
In Kokkos-MOOSE, the dummy `_qp` indexing of the `du_dot_du` term was lifted.
Instead, the current variable component index `datum.comp()` should be passed as an argument.
The following shows the conversion of the example presented in the original page into the Kokkos version:

- For `computeQpResidual()` whose original code is:

```cpp
return _test[_i][_qp] * _u_dot[_qp];
```

the Kokkos version of `computeQpResidualValue()` will look like:

```cpp
return _u_dot(datum, qp);
```

- For `computeQpJacobian()` whose original code is:

```cpp
return _test[_i][_qp] * _phi[_j][_qp] * _du_dot_du[_qp];
```

the Kokkos version of `computeQpJacobianValueValue()` will look like:

```cpp
return _du_dot_du[datum.comp()];
```

See the following source codes of `KokkosTimeDerivative` for an example of a time-derivative kernel:

!listing framework/include/kokkos/kernels/KokkosTimeDerivative.h id=kokkos-time-derivative-header
         caption=The `KokkosTimeDerivative` header file.

!listing framework/src/kokkos/kernels/KokkosTimeDerivative.K id=kokkos-time-derivative-source language=cpp
         caption=The `KokkosTimeDerivative` source file.

## Automatic Differentiation id=kokkos_ad_kernel

Kokkos-MOOSE kernels also support [automatic differentiation (AD)](automatic_differentiation/index.md).
AD kernels can be derived from `Moose::Kokkos::ADKernel` and should be registered with `registerKokkosADResidualObject()`.
AD kernels require `computeQpResidual()` to be defined with the following signature, where everything remains the same with the ordinary kernels except the return type being `Moose::Kokkos::ADReal`:

```cpp
template <typename Derived>
KOKKOS_FUNCTION Moose::Kokkos::ADReal computeQpResidual(const unsigned int i,
                                                        const unsigned int qp,
                                                        AssemblyDatum & datum) const;
```

`computeQpJacobian()` and `computeQpOffDiagJacobian()` are unused, as AD automatically assembles the Jacobian.

!syntax list /Kernels objects=True actions=False subsystems=False

!if-end!

!else
!include kokkos/kokkos_warning.md
