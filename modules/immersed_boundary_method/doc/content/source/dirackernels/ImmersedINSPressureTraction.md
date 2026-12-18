# ImmersedINSPressureTraction

!syntax description /DiracKernels/ImmersedINSPressureTraction

## Overview

`ImmersedINSPressureTraction` is one of the wall terms that the
[ImmersedFlowWall](syntax/ImmersedFlowWall/index.md) block creates; that page describes the full
wall. Write it by hand only to build a wall from individual objects.

When the momentum kernels integrate the pressure gradient by parts, the volume residual contains
$-\int_B \alpha\, p\,\partial_i v_i\,dV$, and the immersed wall must add the pressure traction. For
[!param](/DiracKernels/ImmersedINSPressureTraction/component) $= i$ the kernel adds

!equation id=ins-pressure-traction
(1-\epsilon)\int_\Gamma p\,n_i\,v_i\,dS ,

with $n$ the normal pointing out of the fluid and $\epsilon$ the
[!param](/DiracKernels/ImmersedINSPressureTraction/outside_factor) of the volume weights, which
defaults to the value of the active `[ImmersedIGA]` block. Use one kernel per velocity component.

## Example input syntax

In this example, the traction on the `ux` equation of a sphere wall is written by hand:

!listing modules/combined/test/tests/immersed_boundary_method/sphere.i block=DiracKernels/pressure_ux

!syntax parameters /DiracKernels/ImmersedINSPressureTraction

!syntax inputs /DiracKernels/ImmersedINSPressureTraction

!syntax children /DiracKernels/ImmersedINSPressureTraction
