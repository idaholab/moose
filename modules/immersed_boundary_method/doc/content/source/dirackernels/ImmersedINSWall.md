# ImmersedINSWall

!syntax description /DiracKernels/ImmersedINSWall

## Overview

`ImmersedINSWall` adds two wall terms of a Nitsche no slip or moving wall for the
incompressible Navier-Stokes kernels `INSMass` and `INSMomentumLaplaceForm`. The wall is an
immersed surface $\Gamma$ whose unit normal $n$ points out of the fluid. Two other objects complete
the wall:

- [ImmersedNitscheBC](ImmersedNitscheBC.md), with
  [!param](/DiracKernels/ImmersedNitscheBC/coefficient) equal to the dynamic viscosity, adds the
  viscous consistency, adjoint and penalty terms of each velocity component;
- [ImmersedINSPressureTraction](ImmersedINSPressureTraction.md) adds the pressure traction left by
  integrating the pressure gradient by parts.

The [ImmersedFlowWall](syntax/ImmersedFlowWall/index.md) block creates all three consistently.

## Mass row

With [!param](/DiracKernels/ImmersedINSWall/row) `= mass` and
[!param](/DiracKernels/ImmersedINSWall/component) $= i$, the pressure test function $q$ receives

!equation id=ins-wall-mass
s\,(1-\epsilon)\int_\Gamma q\,(u_i - g_i)\,n_i\,dS ,

with $s=1$ for [!param](/DiracKernels/ImmersedINSWall/formulation) `= symmetric`, the default, and
$s=-1$ for `nonsymmetric`. Here $g$ is [!param](/DiracKernels/ImmersedINSWall/wall_value) and
$\epsilon$ is the [!param](/DiracKernels/ImmersedINSWall/outside_factor) of the volume weights,
which defaults to the value of the active `[ImmersedIGA]` block and must agree with it.

Summed over the components, the term is $s\,(1-\epsilon)\int_\Gamma q\,(u-g)\cdot n\,dS$, the
counterpart of the `INSMass` residual $-\int_B \alpha q\nabla\cdot u\,dV$. Its derivative with respect to
the velocity is $s$ times the transpose of the pressure traction derivative. For $s = 1$ the wall
keeps the symmetry of the volume operator.

At setup, a mass row term checks three conditions: the
[ImmersedNitscheBC](ImmersedNitscheBC.md) on the same velocity and surface uses the same
`formulation`; exactly one [ImmersedINSPressureTraction](ImmersedINSPressureTraction.md) with the
same component acts on that velocity; and the momentum kernels use the Laplace form with
`integrate_p_by_parts = true`.

## Momentum row

With `row = momentum`, the kernel adds an optional transient penalty

!equation id=ins-wall-momentum
\tau_t\,\frac{\rho\,h}{\Delta t}\int_\Gamma (u_i - g_i)\,v_i\,dS ,

with $\tau_t$ = [!param](/DiracKernels/ImmersedINSWall/temporal_penalty), $\rho$ =
[!param](/DiracKernels/ImmersedINSWall/density), $h$ the size of the owning cell and $\Delta t$ the
time step. It keeps the wall strong when $\rho h/\Delta t$ dominates the viscous penalty. Because it
grows as $\Delta t$ shrinks, wall quantities then depend on the time step; see the
[ImmersedFlowWall](syntax/ImmersedFlowWall/index.md) page.

## Example input syntax

In this example, the mass row term of the `ux` component of a sphere wall is written by hand:

!listing modules/combined/test/tests/immersed_boundary_method/sphere.i block=DiracKernels/normal_ux

In this example, the [ImmersedFlowWall](syntax/ImmersedFlowWall/index.md) block adds the transient
penalty to each momentum equation of a cylinder flow started from rest, with
[!param](/ImmersedFlowWall/ImmersedFlowWallAction/temporal_penalty) set to 1:

!listing modules/combined/test/tests/immersed_boundary_method/cylinder_transient.i block=ImmersedFlowWall

!syntax parameters /DiracKernels/ImmersedINSWall

!syntax inputs /DiracKernels/ImmersedINSWall

!syntax children /DiracKernels/ImmersedINSWall
