# FictitiousElementDeletionGenerator

!syntax description /Mesh/FictitiousElementDeletionGenerator

## Overview

`FictitiousElementDeletionGenerator` deletes the background cells that lie entirely in the
fictitious domain of a closed immersed surface. Cells in the physical domain and cells that the
surface cuts are kept. The background mesh is
[!param](/Mesh/FictitiousElementDeletionGenerator/input) and the surface, `EDGE2` loops or `TRI3`
facets, is [!param](/Mesh/FictitiousElementDeletionGenerator/surface).
[!param](/Mesh/FictitiousElementDeletionGenerator/physical_domain) must match the `[ImmersedIGA]`
block, and [!param](/Mesh/FictitiousElementDeletionGenerator/tolerance) must match the length tolerance of the
point containment user object.

[!param](/Mesh/FictitiousElementDeletionGenerator/cut_test) decides which cells count as cut:

- `bounding_box`, the default, keeps a cell whose box overlaps the box of a facet, within the
  tolerance. It may keep a few cells that the surface does not touch.
- `facet_intersection` clips each facet against the cell, enlarged by the tolerance, and keeps the
  cell if anything remains. It needs affine, axis aligned `QUAD4`, `QUAD9`, `HEX8` or `HEX27`
  cells, and a 2D surface in the same XY plane as the background.

Cells the surface does not touch are assigned to a side by a point test at their center.

On a spline background, the generator also keeps every cell and control point that the kept cells
depend on through the extraction operator.

## Cut block

With [!param](/Mesh/FictitiousElementDeletionGenerator/cut_block_id), the cut cells move to a new
block. [ImmersedDerivativeJump](ImmersedDerivativeJump.md) uses this block to select the faces of
cut cells, and a subdomain specific quadrature order can target it. The background must have a
single block, and the ID must be unused. Block restrictions that name the physical cells must
include both blocks.

## Example input syntax

In this example, the cells of a quadratic spline background outside a closed polygon are deleted,
and the cut cells move to block 42:

!listing modules/immersed_boundary_method/test/tests/immersed_iga/flower.i block=Mesh/trim

!syntax parameters /Mesh/FictitiousElementDeletionGenerator

!syntax inputs /Mesh/FictitiousElementDeletionGenerator

!syntax children /Mesh/FictitiousElementDeletionGenerator
