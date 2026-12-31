# GapHeatTransfer

!syntax description /BCs/GapHeatTransfer

## Description

GapHeatTransfer calculates the amount of heat transferred across unmeshed gaps between two different
blocks.

The `quadrature` option is generally recommended for most models. With this option, heat flux is
computed and applied as an integrated boundary condition at the quadrature points on both faces. Use
of the quadrature options generally gives smoother results, although there can be small differences
in the heat flux on the two surfaces. The quadrature formulation includes Jacobian terms for
temperature, motion of the projected point along the paired face, signed gap distance, displaced
surface measure, coordinate-system integration factors, and the gap conductance model. At face
ridges and peaks, the projected reference coordinates are clamped. The Jacobian does not include
the derivative of the optional tangential edge taper or tangential motion along these clamped
projections.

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
