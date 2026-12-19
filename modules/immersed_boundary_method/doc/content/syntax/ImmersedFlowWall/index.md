# ImmersedFlowWall System

!syntax description /ImmersedFlowWall/ImmersedFlowWallAction

## Overview

An immersed no slip or moving wall for the incompressible Navier-Stokes kernels `INSMass` and
`INSMomentumLaplaceForm` consists of several surface terms that must agree with each other. The
wall terms are verified with these two kernels only, and the momentum kernels must integrate the
pressure gradient by parts. Each `[ImmersedFlowWall]` block creates the terms of one surface from
one viscosity, one Nitsche formulation and one set of penalties:

- for each velocity component, [ImmersedNitscheBC](ImmersedNitscheBC.md) with the viscosity as
  its coefficient: the viscous consistency, adjoint and penalty terms;
- for each component, [ImmersedINSPressureTraction](ImmersedINSPressureTraction.md): the pressure
  traction left by integrating the pressure gradient by parts;
- for each component, [ImmersedINSWall](ImmersedINSWall.md) with `row = mass`: the pressure half of
  the Nitsche adjoint term;
- with [!param](/ImmersedFlowWall/ImmersedFlowWallAction/temporal_penalty) above zero,
  [ImmersedINSWall](ImmersedINSWall.md) with `row = momentum`: a transient penalty on each momentum
  equation;
- with [!param](/ImmersedFlowWall/ImmersedFlowWallAction/ghost_penalty) or
  [!param](/ImmersedFlowWall/ImmersedFlowWallAction/pressure_ghost_penalty) above zero,
  [ImmersedDerivativeJump](ImmersedDerivativeJump.md) on the faces of
  [!param](/ImmersedFlowWall/ImmersedFlowWallAction/cut_block_id).

## Weak form

With $\mu$ the viscosity, $g$ the wall velocity, $n$ the normal pointing out of the fluid, $\epsilon$
the `outside_factor` of the volume weights and $s = \pm 1$ the
[!param](/ImmersedFlowWall/ImmersedFlowWallAction/formulation), the wall adds to the momentum
equation of component $i$ and to the mass equation

!equation id=flow-wall-residual
\begin{aligned}
R_{v_i} &= \int_\Gamma (1-\epsilon)\left[-\mu\,\partial_n u_i\, v_i - s\,\mu\,\partial_n v_i\,(u_i-g_i)
  + p\, n_i\, v_i\right] + \frac{\beta\mu}{h}(u_i-g_i)\, v_i \, dS, \\
R_q &= \int_\Gamma s\,(1-\epsilon)\, q\,(u-g)\cdot n \, dS .
\end{aligned}

The two pressure terms are the halves of the Nitsche adjoint coupling, and the block always gives
them the same sign. With $s = 1$, the default, the wall operator is symmetric and the
discretization is adjoint consistent. The ghost penalties follow
[ImmersedDerivativeJump](ImmersedDerivativeJump.md) with $k = \mu$, and use the edge length for $h$ where
the Nitsche penalty uses the cell diagonal. The pressure ghost penalty
carries the sign of the pressure stabilization (PSPG) [!citep](tezduyar1992incompressible) of
`INSMass`, as in the cut cell Stokes method of [!cite](massing2014stabilized).

## Parameters

- [!param](/ImmersedFlowWall/ImmersedFlowWallAction/penalty) = 160, larger than the scalar default
  of 20 in [ImmersedNitscheBC](ImmersedNitscheBC.md). The symmetric wall needs at least 10 to 20
  for stability. On a 3D Stokes sphere, 20 gave 2 to 3 times the wall slip of 160.
- [!param](/ImmersedFlowWall/ImmersedFlowWallAction/ghost_penalty) = 0.01 and
  [!param](/ImmersedFlowWall/ImmersedFlowWallAction/second_ghost_penalty) = 0.001. Without a ghost
  penalty a quadratic case failed to converge. `ghost_penalty = 0` adds no velocity ghost penalty.
- [!param](/ImmersedFlowWall/ImmersedFlowWallAction/pressure_ghost_penalty) is off by default.
- [!param](/ImmersedFlowWall/ImmersedFlowWallAction/temporal_penalty) is off by default. It adds
  $\tau_t \rho h / \Delta t$ times the wall slip to each momentum equation, which keeps the wall
  strong when $\rho h/\Delta t$ is large compared with $\beta\mu/h$. Because it grows as $\Delta t$
  shrinks, wall quantities then depend on $\Delta t$.

## Accuracy

[flow-cylinder] gives the errors on the DFG 2D-1 cylinder [!citep](schafer1996benchmark) with the
defaults and 10 cells per diameter.

!table id=flow-cylinder caption=Errors of the drag coefficient and the pressure difference on the DFG 2D-1 cylinder.
| Splines | Drag coefficient | Pressure difference |
| :- | :- | :- |
| Linear | +2.8% | -1.6% |
| Quadratic | +0.07% | -1.4% |
 A manufactured solution with a moving wall converged with the optimal velocity and
pressure orders at Reynolds numbers 2 and 100. At a cell Reynolds number near 10, the linear
velocity $L^2$ order drops to about 1.5, the order $p + 1/2$ proved for SUPG
[!citep](johnson1984finite).

On a sphere in a channel at Re 20, quadratic splines with 6.4 cells per diameter agree with a
body fitted reference within 1% in the wake and side velocity profiles. Within 0.05 diameters of the
wall the difference is up to 12%. Both differences decrease with mesh refinement. Higher Reynolds numbers need
finer meshes: at Re 100, linear splines with 10 cells per diameter overpredict the recirculation
length by a third, and the difference decreases with refinement.

The Nitsche penalty and the ghost penalties scale with $\mu$, so the wall control weakens as the
Reynolds number grows. Cut cell methods for convection dominated flow add convective terms to both
[!citep](schott2014face, massing2018stabilized), which this block does not provide.

## Example input syntax

In this example, a stationary cylinder is immersed in a linear spline background. The block creates
the wall terms for the velocity components `ux` and `uy` and the pressure `p`, with the velocity
ghost penalty on the faces of block 42, which holds the cut cells:

!listing modules/combined/test/tests/immersed_boundary_method/cylinder.i block=ImmersedFlowWall

Writing the objects by hand remains supported; it is the way to use a tensor viscosity or a
viscosity material property. In this example, the sphere test builds the same wall from individual
objects:

!listing modules/combined/test/tests/immersed_boundary_method/sphere.i block=DiracKernels

!syntax parameters /ImmersedFlowWall/ImmersedFlowWallAction
