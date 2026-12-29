# BSplineBoxMeshGenerator

!syntax description /Mesh/BSplineBoxMeshGenerator

## Overview

`BSplineBoxMeshGenerator` builds one open uniform B-spline patch on a line, a rectangle or a box.
[!param](/Mesh/BSplineBoxMeshGenerator/degree) is 1 or 2, and
[!param](/Mesh/BSplineBoxMeshGenerator/nx), [!param](/Mesh/BSplineBoxMeshGenerator/ny) and
[!param](/Mesh/BSplineBoxMeshGenerator/nz) give the number of knot spans per direction. All
interior knots are simple and all control weights are one.

The mesh has the structure of an isogeometric mesh read from an Exodus file with Bezier extraction
data:

- each control point is a `NodeElem` in the `spline_nodes` block and carries the spline degrees of
  freedom;
- each knot span is one cell of the `bezier` block, a rational Bezier element whose nodes are tied
  to the control points by the Bezier extraction operator.

Use a `RATIONAL_BERNSTEIN` variable of the same degree, which gives the $C^{p-1}$ spline basis. Put
the kernels on the `bezier` block and a `NullKernel` on `spline_nodes`. The mesh is replicated.
[FictitiousElementDeletionGenerator](FictitiousElementDeletionGenerator.md) can trim it to the
immersed surface.

## Example input syntax

In this example, a degree 2 patch on the unit square has `nx` spans in each direction:

!listing modules/immersed_boundary_method/test/tests/immersed_iga/flower.i block=Mesh/box

!syntax parameters /Mesh/BSplineBoxMeshGenerator

!syntax inputs /Mesh/BSplineBoxMeshGenerator

!syntax children /Mesh/BSplineBoxMeshGenerator
