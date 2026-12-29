# ImmersedAdvectiveFluxBC

!syntax description /DiracKernels/ImmersedAdvectiveFluxBC

## Overview

`ImmersedAdvectiveFluxBC` is the boundary term of a scalar $c$, such as a temperature or a
concentration, carried by a given velocity $b$. It is not a flow wall: the velocity is an input
functor, not a solution variable. When the advection term is written in conservative form and
integrated by parts, $-\int_B \alpha\, c\, b\cdot\nabla v\, dV$, it leaves the surface term

!equation id=advective-flux
(1-\epsilon)\int_\Gamma (b\cdot n)\, c_b\, v\, dS ,

with $n$ the normal pointing out of the physical domain and $1-\epsilon$ the jump of the volume
weight across the surface, 1 without an `[ImmersedIGA]` block. Where the flow leaves the domain,
$b\cdot n > 0$ and $c_b$ is the solution. Where it enters, $c_b$ is
[!param](/DiracKernels/ImmersedAdvectiveFluxBC/inflow_value). Each facet is treated on its own,
also where MOOSE merges coincident surface points.

It pairs with a conservative advection kernel such as
[ConservativeAdvection](ConservativeAdvection.md). A nonconservative advection kernel leaves no
surface term, so adding this object to it would add a flux that the equation does not contain.

[ImmersedFluxBC](ImmersedFluxBC.md) is different: it prescribes the diffusive flux $k\,\partial_n u$,
a Neumann condition. A transported scalar with diffusion uses both, as in the example below.

## Example input syntax

In this example, the scalar `u` is transported by the velocity `flow_velocity` through an immersed
cube. The inflow value is the exact solution, and a second object prescribes the diffusive flux:

!listing modules/immersed_boundary_method/test/tests/transport/transport.i block=DiracKernels

!syntax parameters /DiracKernels/ImmersedAdvectiveFluxBC

!syntax inputs /DiracKernels/ImmersedAdvectiveFluxBC

!syntax children /DiracKernels/ImmersedAdvectiveFluxBC
