# Immersed Boundary Method Module

The Immersed Boundary Method module solves continuous finite element problems on a fixed
Cartesian background mesh that does not follow the geometry. A closed faceted surface marks the
physical domain: `EDGE2` loops in 2D, or a `TRI3` triangulation such as an STL file in 3D. Cells
that the surface cuts keep their full basis and are integrated with quadrature weights fitted to
the cut, as in the finite cell method.
Boundary conditions are imposed weakly on the surface with Nitsche's method, and a ghost penalty on
the faces of cut cells keeps the system well conditioned. On the B-spline background of
[BSplineBoxMeshGenerator](BSplineBoxMeshGenerator.md) this is an immersogeometric method.
The [ImmersedIGA system page](syntax/ImmersedIGA/index.md) gives the references.

The module complements two others. The XFEM module moves and cuts the mesh along an evolving
crack and enriches the basis; this module keeps a static surface and the standard basis, and uses
the same quadrature weight hook of the framework. The Shifted Boundary Method module imposes
boundary data on a surrogate boundary made of whole cell faces; this module integrates over the
true faceted surface and the cut cells.

## Capabilities

- +Background mesh+: an existing Cartesian Lagrange mesh, or one open uniform B-spline patch of
  degree one or two from [BSplineBoxMeshGenerator](BSplineBoxMeshGenerator.md).
  [FictitiousElementDeletionGenerator](FictitiousElementDeletionGenerator.md) removes the cells
  that lie entirely outside the physical domain and moves the cut cells to their own block.
- +Volume integration+: the [ImmersedIGA](syntax/ImmersedIGA/index.md) block fits the quadrature
  weights of each cut cell to the exact polynomial moments of the faceted cut region.
- +Surface integration+: [ImmersedSurfaceQuadrature](ImmersedSurfaceQuadrature.md) integrates over
  the facets, split at the cell faces.
- +Scalar boundary conditions+: prescribed values with [ImmersedNitscheBC](ImmersedNitscheBC.md),
  fluxes with [ImmersedFluxBC](ImmersedFluxBC.md) and upwind advective fluxes with
  [ImmersedAdvectiveFluxBC](ImmersedAdvectiveFluxBC.md).
- +Incompressible flow walls+: the [ImmersedFlowWall](syntax/ImmersedFlowWall/index.md) block adds
  a no slip or moving wall for the finite element Navier-Stokes kernels `INSMass` and
  `INSMomentumLaplaceForm`.
- +Stabilization+: the ghost penalty [ImmersedDerivativeJump](ImmersedDerivativeJump.md).

## Scope

The module supports continuous finite element variables, one physical side of a static surface per
problem, and implicit time integration. The default volume and surface rules need affine,
axis aligned `QUAD` or `HEX` background cells.

## Getting started

The [ImmersedIGA system page](syntax/ImmersedIGA/index.md) describes the method, a complete
example and the choice of parameters. The inputs in `modules/immersed_boundary_method/test/tests`
cover:

- a manufactured problem on a nonconvex polygon, with convergence and time integration checks;
- exact cut cell moments in 2D and 3D, including a torus;
- Nitsche conditions in Cartesian and axisymmetric coordinates;
- transport on a trimmed spline mesh.

Flow past a sphere and a cylinder, which couples the wall terms with the Navier-Stokes module, is in
`modules/combined/test/tests/immersed_boundary_method`.
