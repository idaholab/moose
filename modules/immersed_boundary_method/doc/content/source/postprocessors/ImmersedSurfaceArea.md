# ImmersedSurfaceArea

!syntax description /Postprocessors/ImmersedSurfaceArea

## Overview

`ImmersedSurfaceArea` reports the sum of the weights of an
[ImmersedSurfaceQuadrature](ImmersedSurfaceQuadrature.md), given by
[!param](/Postprocessors/ImmersedSurfaceArea/surface_quadrature). This is the length of the surface
in 2D and its area in 3D. In axisymmetric coordinates each weight includes $2\pi r$, so the sum is
the area of the surface of revolution.

## Example input syntax

In this example, the postprocessor reports the perimeter of a polygon with 200 edges:

!listing modules/immersed_boundary_method/test/tests/immersed_iga/flower.i block=Postprocessors/length

!syntax parameters /Postprocessors/ImmersedSurfaceArea

!syntax inputs /Postprocessors/ImmersedSurfaceArea

!syntax children /Postprocessors/ImmersedSurfaceArea
