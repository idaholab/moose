# ImmersedDerivativeJump

!syntax description /DGKernels/ImmersedDerivativeJump

## Overview

`ImmersedDerivativeJump` is the ghost penalty of the immersed boundary module; the
[ImmersedIGA system page](syntax/ImmersedIGA/index.md) gives its references. It penalizes the jumps of the first and second
normal derivatives across interior faces. This ties the small physical part of a cut cell to its
neighbours and keeps the system well conditioned whatever the cut:

!equation id=derivative-jump-term
\int_F \gamma_1\, k\, h\, [\partial_n u][\partial_n v]
  + \gamma_2\, k\, h^3\, [\partial_{nn} u][\partial_{nn} v]\, dS .

Here $\gamma_1$ is [!param](/DGKernels/ImmersedDerivativeJump/ghost_penalty) and $\gamma_2$ is
[!param](/DGKernels/ImmersedDerivativeJump/second_ghost_penalty). $k$ is
[!param](/DGKernels/ImmersedDerivativeJump/coefficient): the diffusivity of
$-\nabla\cdot(k\nabla u)$, or the dynamic viscosity for a velocity component. $h$ is the smaller
edge length of the two cells that share the face; the Nitsche penalty of
[ImmersedNitscheBC](ImmersedNitscheBC.md) uses the cell diagonal instead. Both coefficients are dimensionless, so one
value serves any operator coefficient and unit system. The face is integrated in full,
including its fictitious part.

On a Cartesian background, a spline of degree $p$ is $C^{p-1}$ across interior faces and its normal
derivatives of order above $p$ vanish, so only the derivative of order $p$ can jump. A linear spline
sees only $\gamma_1$ and a quadratic spline only $\gamma_2$. A quadratic $C^0$ Lagrange basis sees
both. The jumps of a smooth solution vanish, so the term does not
change the problem being solved. At a material interface the derivatives do jump; do not select
faces that lie on one.

The defaults, $\gamma_1 = 0.01$ and $\gamma_2 = 0.001$, are discussed on the
[ImmersedIGA system page](syntax/ImmersedIGA/index.md#choosing-the-parameters).
With [!param](/DGKernels/ImmersedDerivativeJump/cut_block_id), only the faces with at least one
cell in that block are penalized.
[FictitiousElementDeletionGenerator](FictitiousElementDeletionGenerator.md) moves the cut cells to
such a block.

## Pressure ghost penalty

With [!param](/DGKernels/ImmersedDerivativeJump/scaling) `= pressure`, the term acts on the
pressure of the incompressible Navier-Stokes equations, with $k = \mu$ the dynamic viscosity:

!equation id=derivative-jump-pressure
-\int_F \frac{\gamma_1 h^3}{\mu}\, [\partial_n p][\partial_n q]
  + \frac{\gamma_2 h^5}{\mu}\, [\partial_{nn} p][\partial_{nn} q]\, dS .

The negative sign matches the pressure stabilization (PSPG) of `INSMass`. The [ImmersedFlowWall](syntax/ImmersedFlowWall/index.md) block
leaves it off by default.

## Example input syntax

In this example, the ghost penalty acts on the scalar `u` on the faces of the cut cells in block
42 of a quadratic spline background, so only the second derivative term is active:

!listing modules/immersed_boundary_method/test/tests/immersed_iga/flower.i block=DGKernels

In this example, the three velocity components of a sphere flow each receive a ghost penalty
scaled by the viscosity:

!listing modules/combined/test/tests/immersed_boundary_method/sphere.i block=DGKernels

!syntax parameters /DGKernels/ImmersedDerivativeJump

!syntax inputs /DGKernels/ImmersedDerivativeJump

!syntax children /DGKernels/ImmersedDerivativeJump
