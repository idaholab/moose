# GapHeatTransfer

!syntax description /BCs/GapHeatTransfer

## Description

GapHeatTransfer calculates the amount of heat transferred across unmeshed gaps between two different
blocks.

The `quadrature` option is generally recommended for most models. With this option, heat flux is
computed and applied as an integrated boundary condition at the quadrature points on both faces. Use
of the quadrature options generally gives smoother results, although there can be small differences
in the heat flux on the two surfaces. With `quadrature = false` (the default), the Jacobian omits
the terms that couple the two sides of the gap, so `NEWTON` solves need the `quadrature` option, see
[ThermalContact](syntax/ThermalContact/index.md).

It is also important to use the appropriate `gap_geometry_type` parameter (PLATE, CYLINDER, or
SPHERE) for the model geometry.

Two-dimensional Cartesian geometries are not restricted to be in or parallel to the X-Y coordinate plane.

See [GeometricSearchData.md] for more information on the treatment of
geometric pairing between boundaries across a gap.

## Example Input syntax

!listing modules/heat_transfer/test/tests/heat_conduction/2d_quadrature_gap_heat_transfer/nonmatching.i block=ThermalContact

!syntax parameters /BCs/GapHeatTransfer

!syntax inputs /BCs/GapHeatTransfer

!syntax children /BCs/GapHeatTransfer
