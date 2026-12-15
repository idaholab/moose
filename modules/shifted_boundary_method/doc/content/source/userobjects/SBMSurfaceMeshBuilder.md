# SBMSurfaceMeshBuilder

`SBMSurfaceMeshBuilder` prepares the geometric data structures required by
[`UnsignedDistanceToSurfaceMesh`](functions/UnsignedDistanceToSurfaceMesh.md) and
other distance-based components. It processes a source mesh—identified by the
`interface_mesh` parameter—to build the surface-element wrappers (a `SurfaceElementSet`
of `SurfaceElement` objects) and a centroid k-d tree for efficient nearest-neighbor
queries.

Like [BoundaryMeshBuilder.md], this builder accepts replicated and distributed surface meshes.
The surface mesh must have one fewer dimension than the background mesh. Users can configure
the k-d tree leaf size to balance build time against query speed or enable watertightness checks
to validate the boundary topology. Other objects in the simulation can reuse these data structures.

!syntax description /UserObjects/SBMSurfaceMeshBuilder

!syntax parameters /UserObjects/SBMSurfaceMeshBuilder

!syntax inputs /UserObjects/SBMSurfaceMeshBuilder

!syntax children /UserObjects/SBMSurfaceMeshBuilder
