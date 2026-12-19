# ImmersedSurfaceQuadrature

!syntax description /UserObjects/ImmersedSurfaceQuadrature

## Overview

`ImmersedSurfaceQuadrature` builds the quadrature points on the immersed surface that the boundary
kernels loop over. It takes the surface mesh from
[!param](/UserObjects/ImmersedSurfaceQuadrature/builder), and the classifier and physical side from
[!param](/UserObjects/ImmersedSurfaceQuadrature/in_out_test) and
[!param](/UserObjects/ImmersedSurfaceQuadrature/physical_domain).

Each point belongs to the background cell that contains it and is owned by the MPI rank of that
cell. Its normal points out of the physical domain and is found by probing both sides of the
facet. The background mesh must enclose the whole surface. The points are rebuilt when the mesh
changes. [BoundaryMeshBuilder](BoundaryMeshBuilder.md) gathers a distributed surface on every rank.

## Facet splitting

With [!param](/UserObjects/ImmersedSurfaceQuadrature/partition_on_grid) `= true`, the default, each
`EDGE2` or `TRI3` facet is clipped against the cells it crosses, and every piece gets a Gauss rule of
[!param](/UserObjects/ImmersedSurfaceQuadrature/order). A piece then lies in one cell, so the rule
integrates the trace of one polynomial. This needs affine, axis aligned `QUAD4`/`QUAD9` or
`HEX8`/`HEX27` cells. A facet that lies exactly on a cell face is assigned to the cell on the
physical side. The pieces of each facet must add up to the whole facet; the object stops with an
error when part of a facet lies outside the cells it searches.

With `partition_on_grid = false`, each facet is split uniformly into pieces no larger than
[!param](/UserObjects/ImmersedSurfaceQuadrature/subdivision_ratio) times the smallest background
cell size. This works on any background, but a piece can cross a cell face, where the trace
changes from one polynomial to the next.

The rule integrates the faceted surface you supply, not the smooth surface it approximates.

## Example input syntax

In this example, the points are built on the 200-edge polygon of the flower test, with the facets
split at the cell faces:

!listing modules/immersed_boundary_method/test/tests/immersed_iga/flower.i block=UserObjects/surface_quadrature

!syntax parameters /UserObjects/ImmersedSurfaceQuadrature

!syntax inputs /UserObjects/ImmersedSurfaceQuadrature

!syntax children /UserObjects/ImmersedSurfaceQuadrature
