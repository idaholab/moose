# SurfaceMeshBySubdomainBuilder

`SurfaceMeshBySubdomainBuilder` prepares the geometric data structures used by
[`PointInSubdomainCheckUO`](userobjects/PointInSubdomainCheckUO.md) for per-subdomain
in-out testing. It processes a source surface mesh, identified by the `complete_boundary_mesh`
parameter, and groups its boundary elements into one `SurfaceElementSet` per subdomain ID.
The per-subdomain sets are exposed for reuse by other objects in the simulation.

Like [BoundaryMeshBuilder.md], this builder accepts replicated and distributed surface meshes.
The surface mesh must have one fewer dimension than the background mesh.
[PointInSubdomainCheckUO.md] uses these sets to build its k-d trees for nearest-neighbor queries.

## Usage

Set `complete_boundary_mesh` to the name under which the surface mesh was stored using the
`MeshGenerator` `save_with_name` parameter.
Because the boundary loops must be closed for a reliable in-out test, consider enabling
`check_watertightness` when preparing a new mesh.

!syntax description /UserObjects/SurfaceMeshBySubdomainBuilder

!syntax parameters /UserObjects/SurfaceMeshBySubdomainBuilder

!syntax inputs /UserObjects/SurfaceMeshBySubdomainBuilder

!syntax children /UserObjects/SurfaceMeshBySubdomainBuilder
