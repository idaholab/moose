# TriangleManifold

`TriangleManifold` classifies points against closed triangulated (`TRI3`) shells
in 3-D. The facets of each shell must be consistently oriented. Given a prepared 2-D surface mesh it
validates that the mesh forms a closed 2-manifold, builds a lightweight yz-plane
acceleration grid, and answers point-in-solid queries.

The classifier first rejects points outside the global bounding box expanded by
`surface_tolerance`. It then queries the yz grid and checks the distance to the
candidate triangles. Points within `surface_tolerance` of a triangle are on the
surface. At other points it counts intersections along a fixed +x ray. An odd
count indicates the interior. When the ray grazes an edge or vertex, the
classifier sums the oriented solid angles, divides by $4\pi$, and takes the
parity of the nearest integer. Reversing an entire shell preserves this parity,
including for nested shells around a cavity.

The class exposes `contains()`, which returns true for interior and on-surface
points, and `sideness()`, which returns `SurfaceSide::INSIDE`, `::OUTSIDE`, or
`::ON`. On-surface points are detected before parity counting, so `sideness()`
and `contains()` agree (`contains() == sideness() != OUTSIDE`).

This engine backs the `fixed_x_ray` method of [PointInPolyhedronCheckUO.md]
(via [PointContainmentClassifier.md]). It supports only 3-D `TRI3` surfaces. The
referenced mesh must be serialized and must outlive the object; any geometric
transforms should be applied to the mesh before construction.
