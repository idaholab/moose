# ImmersedNitscheBC

!syntax description /DiracKernels/ImmersedNitscheBC

## Overview

`ImmersedNitscheBC` imposes $u=g$ on an immersed surface with Nitsche's method
for an operator of the form $-\nabla\cdot(k\nabla u)$. Set
[!param](/DiracKernels/ImmersedNitscheBC/value) to $g$ and give the same diffusion coefficient $k$
that the volume operator uses. The normal $n$ points out of the physical side chosen in
[ImmersedSurfaceQuadrature](ImmersedSurfaceQuadrature.md).

The kernel adds the consistency, adjoint and penalty terms

!equation id=nitsche-bc-residual
\int_\Gamma -(1-\epsilon)\, k\,\partial_n u\, v - s\,(1-\epsilon)\, k\,\partial_n v\,(u-g)
  + \frac{\beta k}{h}(u-g)\, v \, dS ,

where $s=-1$ for the default nonsymmetric form and $s=1$ for the symmetric form
([!param](/DiracKernels/ImmersedNitscheBC/formulation)), and $\beta$ is
[!param](/DiracKernels/ImmersedNitscheBC/penalty). The length $h$ is the largest vertex distance of
the background cell that owns the surface point, which is the cell diagonal on a Cartesian grid.
The ghost penalty of [ImmersedDerivativeJump](ImmersedDerivativeJump.md) uses the edge length
instead.
On a flow wall, the pressure half of the adjoint term is added by
[ImmersedINSWall](ImmersedINSWall.md), which must use the same `formulation`; the run stops with an
error otherwise.

The nonsymmetric form is coercive for any $\beta > 0$. The symmetric form, which is adjoint
consistent, needs $\beta$ above the constant of the discrete trace inequality on the worst cut
cell. The ghost penalty of
[ImmersedDerivativeJump](ImmersedDerivativeJump.md) keeps that constant bounded on small cuts.
For linear and quadratic splines the measured threshold was 10 to 20 at both degrees. The trace
constant of a $C^0$ element grows like $p^2$, so on a $C^0$ Lagrange
background of degree $p$, scale the penalty with $p^2$. The default of 20 is for scalar problems; the
[ImmersedFlowWall](syntax/ImmersedFlowWall/index.md) block uses 160 for flow walls. Both, and the references for this page, are
discussed on the [ImmersedIGA system page](syntax/ImmersedIGA/index.md#choosing-the-parameters).

## Coefficients that depend on the solution

If $k$ depends on the solution, give it as an AD material property with [!param](/DiracKernels/ImmersedNitscheBC/coefficient_property).
Its derivatives then enter the Jacobian.

## Finite cell weight of the wall fluxes

With an active `[ImmersedIGA]` block, the consistency and adjoint fluxes are multiplied by
$1-\epsilon$, where $\epsilon$ is [!param](/ImmersedIGA/ImmersedIGAAction/outside_factor), the same factor that
[ImmersedINSWall](ImmersedINSWall.md) and
[ImmersedINSPressureTraction](ImmersedINSPressureTraction.md) use. The penalty is not scaled. The
surface quadrature must use the same classifier and physical side as the volume weights.
Without `[ImmersedIGA]` the factor is one.

## Tensor diffusion

For $-\nabla\cdot(K\nabla u)$, set [!param](/DiracKernels/ImmersedNitscheBC/tensor_coeff) to the same tensor you give the framework
`AnisotropicDiffusion` kernel. You can also set [!param](/DiracKernels/ImmersedNitscheBC/tensor_coefficient_property) to the AD
`RealTensorValue` property used by `ADMatAnisoDiffusion`. The symmetric part of the tensor must be
positive definite on the Dirichlet surface.

For a unit outward normal $n$, the consistency term uses $n\cdot K\nabla u$, the adjoint term uses
$n\cdot K^T\nabla v$, and the penalty coefficient is $\beta\,(n\cdot K n)/h$. A symmetric tensor
with the symmetric Nitsche sign gives a symmetric bilinear form for fixed coefficients. When MOOSE
merges quadrature points, each facet keeps its own normal in the penalty.

## Materials on arbitrary points

If a bulk kernel and this Dirac kernel share a constant material, set `constant_on = ELEMENT` on
the material, for example on `ADConstantAnisotropicMobility`. MOOSE then copies the value to every
point of the current rule, including Dirac points. The `SUBDOMAIN` setting stores the property for
the ordinary quadrature rule, and that rule can have a different number of points. The kernel
reports an error when the material that gives its coefficient uses `SUBDOMAIN`. Apply the same
settings to any material property that is used to compute that coefficient. For a property that
depends on position or on the solution, use `constant_on = NONE`, so that it is evaluated at each
surface point.

## Example input syntax

!listing modules/immersed_boundary_method/test/tests/immersed_iga/flower.i block=DiracKernels/nitsche

For a vector problem, the no slip condition on the sphere uses one kernel per velocity component:

!listing modules/combined/test/tests/immersed_boundary_method/sphere.i block=DiracKernels/no_slip_ux

!syntax parameters /DiracKernels/ImmersedNitscheBC

!syntax inputs /DiracKernels/ImmersedNitscheBC

!syntax children /DiracKernels/ImmersedNitscheBC
