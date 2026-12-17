# HSCoupler2D2DRadiationBC

This BC applies the heat fluxes for 2D heat structures in a [HSCoupler2D2DRadiation.md],
where the heat fluxes are computed using [HSCoupler2D2DRadiationUserObject.md].
It does not include any geometric factor, so it is intended for coordinate systems that
already account for the geometry, such as Cartesian or the native RZ coordinate system.
For XY coordinates interpreted as general cylindrical coordinates, see [HSCoupler2D2DRadiationRZBC.md].

!syntax parameters /BCs/HSCoupler2D2DRadiationBC

!syntax inputs /BCs/HSCoupler2D2DRadiationBC

!syntax children /BCs/HSCoupler2D2DRadiationBC
