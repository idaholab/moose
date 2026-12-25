# ImmersedFluxBC

!syntax description /DiracKernels/ImmersedFluxBC

## Overview

`ImmersedFluxBC` prescribes the flux $q = k\,\nabla u\cdot n$ on the immersed surface for an
operator $-\nabla\cdot(k\nabla u)$, with $n$ the normal pointing out of the physical domain. It adds
$-(1-\epsilon)\int_\Gamma q\,v\,dS$ to the residual, where $1-\epsilon$ is the jump of the volume
weight across the surface and is 1 without an `[ImmersedIGA]` block. Give exactly one of:

- [!param](/DiracKernels/ImmersedFluxBC/flux), the scalar $q$;
- [!param](/DiracKernels/ImmersedFluxBC/flux_vector), a function giving $k\nabla u$, which the kernel
  projects onto the facet normal.

For a physical flux $j = -k\nabla u$, a positive $q$ means flow into the physical domain.

## Example input syntax

In this example, the flux of a manufactured transport solution is prescribed on an immersed cube
through its flux vector:

!listing modules/immersed_boundary_method/test/tests/transport/transport.i block=DiracKernels/prescribed_flux

!syntax parameters /DiracKernels/ImmersedFluxBC

!syntax inputs /DiracKernels/ImmersedFluxBC

!syntax children /DiracKernels/ImmersedFluxBC
