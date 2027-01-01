# Shallow Water Module

The module solves the 2D shallow water equations (SWE) for the water depth $h$ and the momentum
$(hu, hv)$ over a bed of elevation $b$ with cell-centered finite volumes.

## Objects

The objects use the MOOSE finite volume system (`MooseVariableFVReal` variables, `FVKernels`,
`FVBCs`). The flux kernel and the boundary conditions are each declared once, on `variable = h`,
and assemble the mass and all momentum equations with automatic differentiation. On a surface
mesh embedded in three dimensions, such as a sphere, the momentum is a Cartesian vector with the
third component `hw`. The scheme is
well-balanced (a lake at rest over a non-flat bed is preserved) and handles wet-dry fronts; see
[SWEFVFluxKernel.md] for the formulation.

- [SWEFVFluxKernel.md]: HLL or HLLC face fluxes with hydrostatic reconstruction, the bed slope
  term and an optional limited linear reconstruction.
- [SWEFVWallBC.md]: Impermeable free-slip wall.
- [SWEFVOutflowBC.md]: Outflow boundary.
- [SWEFVStageDischargeBC.md]: Boundary with prescribed stage or discharge.
- [SWEFVFrictionSource.md]: Bed friction source for the momentum equations.
- [SWEFVCoriolisSource.md]: Coriolis force in a rotating frame, for planar meshes and spheres.
- [SWEFVTidalForce.md]: Tide-generating force of the Sun and the Moon on a sphere.
- [SWECFLTimeStepSize.md]: CFL-limited time step size for explicit time integration.
- [SWELongitudeLatitudeFunction.md]: Evaluates geographic data, such as bathymetry tabulated in
  longitude and latitude, on a sphere.
- [SWELongitudeLatitudeImageSubdomainGenerator.md]: Assigns subdomains on a sphere from an image
  in longitude and latitude, for example to separate ocean from land.

Each variable additionally needs an [FVTimeKernel.md].

## Benchmarks

`test/tests/benchmarks/dam_break_stoker` holds the wet-bed dam break of Stoker (1957) in
`stoker_fv.i`. It starts from the exact self-similar solution and reports the L1 errors of depth
and momentum against it for convergence studies under mesh and time step refinement.

`test/tests/benchmarks/dam_break_ritter` is the dry-bed dam break of Ritter (1892) and
`test/tests/benchmarks/geostrophic_sphere` the steady geostrophic flow on a rotating sphere of
Williamson et al. (1992), test case 2.
