# BoundaryMeshBuilder

`BoundaryMeshBuilder` owns a saved boundary mesh and the surface-element wrappers
built from it, exposing both for reuse by point-containment and
distance user objects. It is the sole retriever of the saved mesh: a mesh saved
through a [MeshGenerator](syntax/Mesh/index.md)'s `save_with_name` parameter has
single-retrieval semantics, so exactly one object may own it. Consumers hold a
non-owning reference to this builder rather than retrieving the saved mesh again.

## Description

The builder prepares the saved mesh named by `boundary_mesh`. The boundary mesh
may be replicated or distributed. Each MPI rank holds the complete boundary mesh
in memory for point-containment and distance queries. The background mesh must
have one more dimension than the boundary mesh, such as a 2-D surface in a 3-D domain.

The surface-element wrappers (the `SurfaceElementSet`) are built lazily on first
use, so backends that classify from the mesh directly (such as the `fixed_x_ray`
[TriangleManifold.md] engine) pay no allocation for a set they never read.

When `check_watertightness = true` the builder reports, via an informational
message, whether every surface element has a neighbor on every side. A
non-watertight surface may not be suitable for in-out tests.

## Example Input Syntax

```
[UserObjects]
  [surface_builder]
    type = BoundaryMeshBuilder
    boundary_mesh = boundary_mesh
  []
[]
```

!syntax description /UserObjects/BoundaryMeshBuilder

!syntax parameters /UserObjects/BoundaryMeshBuilder

!syntax inputs /UserObjects/BoundaryMeshBuilder

!syntax children /UserObjects/BoundaryMeshBuilder
