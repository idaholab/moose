# SWEFVWallBC

!syntax description /FVBCs/SWEFVWallBC

## Overview

The wall is imposed through a ghost state that mirrors the boundary cell: same depth $h$ and bed
elevation $b$, and the momentum reflected about the wall,

!equation
(h\vec{u})_{ghost} = h\vec{u} - 2 \left(h\vec{u} \cdot \vec{n}\right) \vec{n},

with $\vec{n}$ the unit normal pointing out of the domain. The normal momentum is reversed and the
tangential momentum is kept, so the wall is free-slip. The boundary flux is the numerical flux
between the boundary cell and the ghost state, evaluated as in [SWEFVFluxKernel.md] (hydrostatic
reconstruction, HLL or HLLC selected by `flux`, bed slope pressure term). It has zero mass flux
and carries the hydrostatic pressure of the boundary cell. The boundary cell values are used at
the face without reconstruction.

Like [SWEFVFluxKernel.md], the boundary condition is declared once, on `variable = h`, and
assembles the mass and both momentum equations. Use the same `gravity`, `bathymetry` and
`dry_depth` as in the flux kernel.

!listing modules/shallow_water/test/tests/benchmarks/dam_break_stoker/stoker_fv.i block=FVBCs

!syntax parameters /FVBCs/SWEFVWallBC

!syntax inputs /FVBCs/SWEFVWallBC

!syntax children /FVBCs/SWEFVWallBC
