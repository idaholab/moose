# ADVectorDGKernel

## Description

`ADVectorDGKernel` is the base class for discontinuous Galerkin (DG) kernels on vector variables
(for example `MONOMIAL_VEC`, `LAGRANGE_VEC`, `RAVIART_THOMAS` or `NEDELEC_ONE`) making use of
automatic differentiation. It is the vector analogue of [ADDGKernel](/ADDGKernel.md): a derived
class implements `computeQpResidual(type)`, the contribution of an interior face to the residual
of the element side (`type = Moose::Element`) or of the neighbor side (`type = Moose::Neighbor`)
at the current quadrature point, for the current test function. The base class accumulates the
residuals and, with forward automatic differentiation, the element/element, element/neighbor,
neighbor/element and neighbor/neighbor Jacobian blocks, including the coupling to other variables.

A derived class has access to the vector test functions `_test` and `_test_neighbor` and to the
vector solution `_u` and `_u_neighbor` (`ADRealVectorValue`) on both sides of the face, and to the
face normal `_normals` pointing from the element to the neighbor.

### Gradients

Unlike [ADDGKernel](/ADDGKernel.md), `ADVectorDGKernel` does not request the gradients of the
solution and of the test functions. For vector variables, and especially for H(div) and H(curl)
elements, face gradients require the second derivatives of the geometric map and can dominate the
cost of assembly for kernels that do not use them. A derived class that needs them requests them in
its constructor, for example:

```
_grad_u(_var.adGradSlnFace()),
_grad_u_neighbor(_var.adGradSlnNeighbor()),
_grad_test(_var.gradPhiFace()),
_grad_test_neighbor(_var.gradPhiFaceNeighbor())
```

### Per-point precomputation

`computeQpResidual` is called once for every test function at each quadrature point. A derived
class can override `initQpResidual(type)`, which is called once per quadrature point before
the loop over the test functions, to compute quantities that do not depend on the test function (a
numerical face flux, for example) once per point. This is the same hook as in
[ArrayDGKernel](/ArrayDGKernel.md).

### Saving the residual and the Jacobian

The deprecated `save_in` and `diag_save_in` parameters are not supported. To save this kernel's
residual or the diagonal of its Jacobian in an auxiliary variable, add the contributions to a tagged
vector or matrix with `extra_vector_tags` or `extra_matrix_tags`, and transfer them to the auxiliary
variable with a [TagVectorAux](/TagVectorAux.md) or a [TagMatrixAux](/TagMatrixAux.md).

## Example

The test object `ADVectorDGDiffusion` implements symmetric interior penalty diffusion of a vector
variable, the analogue of [ADDGDiffusion](/ADDGDiffusion.md) applied to each component. The test
below solves the same problem for a `MONOMIAL_VEC` variable and, with `ADDGDiffusion`, for two
`MONOMIAL` variables, and checks that the components agree:

!listing test/tests/dgkernels/ad_vector_dg_diffusion/ad_vector_dg_diffusion.i block=DGKernels
