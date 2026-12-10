# SCMQuadCoreMeshGenerator

!syntax description /Mesh/SCMQuadCoreMeshGenerator

## Overview

!! Intentional comment to provide extra spacing

This mesh generator places square-lattice subchannel assemblies on a rectangular core lattice and
merges them into one mesh. The assemblies are not connected: there are no inter-assembly gaps and no
crossflow between assemblies. It is the square-lattice counterpart of [SCMTriCoreMeshGenerator.md].

Each entry of [!param](/Mesh/SCMQuadCoreMeshGenerator/inputs) is an
[SCMQuadAssemblyMeshGenerator.md] or an [SCMQuadDuctMeshGenerator.md] for a 1D subchannel core
mesh, or an [SCMQuadVisualizationAssemblyMeshGenerator.md] for a 3D visualization core mesh. In a 3D
visualization assembly mesh, each subchannel and pin is meshed in 3D with prism elements. Such a
mesh is used only to visualize results: the SCM solution is computed on the 1D mesh and copied onto
the 3D mesh with [SCMSolutionTransfer.md], as in the single-assembly example
`examples/MultiApp/fuel_assembly.i`. A 3D visualization core built with the same pattern and pitch
as a 1D core places each 3D assembly over the 1D assembly with the same index.

Each assembly is generated centered at the origin and is translated so that its center lies on its
lattice position. The inputs may differ in size, including `nx` and `ny`, as long as no two placed
assemblies overlap. The outer duct of an assembly is $(n_x - 1)\,p + 2 g$ wide and
$(n_y - 1)\,p + 2 g$ high, where $p$ is the subchannel `pitch` and $g$ the `side_gap`, whether or
not an [SCMQuadDuctMeshGenerator.md] builds a duct mesh for it, so the check applies equally to
assemblies with and without a duct mesh. Two ducts
overlap when their center offset is shorter than the sum of their half widths in $x$ and shorter
than the sum of their half heights in $y$; ducts that exactly touch are allowed. Every pair of
placed assemblies is checked, so an assembly does not have to fit inside its
[!param](/Mesh/SCMQuadCoreMeshGenerator/assembly_pitch) by
[!param](/Mesh/SCMQuadCoreMeshGenerator/assembly_pitch) lattice cell: a wide assembly may extend
into a neighboring cell that is empty or holds a narrower assembly, as long as no two ducts
overlap.

[!param](/Mesh/SCMQuadCoreMeshGenerator/pattern) uses the row syntax of
`PatternedCartesianMeshGenerator`: each entry is an index into
[!param](/Mesh/SCMQuadCoreMeshGenerator/inputs), and `-1` marks an empty position. The lattice may
have any number of rows and columns, but all rows must have the same length. The first row is placed
at $+y$, the entries of a row are placed from $-x$ to $+x$, and the lattice is centered on the
origin. Neighboring positions are [!param](/Mesh/SCMQuadCoreMeshGenerator/assembly_pitch) apart in
$x$ and in $y$.

Placed assemblies are numbered $k = 0, 1, \ldots$ in pattern order, skipping empty positions. Every
subdomain and boundary of assembly $k$ receives a new id and has `_k` appended to its name, for
example `subchannel_0`, `fuel_pins_0`, `inlet_0`, and `outlet_0`. Every element of assembly $k$ also
stores $k$ in the `assembly_id` extra element integer.

Because the subdomains are renamed, the auxiliary variables that SCM adds automatically on the
`subchannel` and `fuel_pins` subdomains (see [SCMAuxVariables.md]) are not defined on a core mesh.
Variables restricted to subdomains must list the renamed subdomains.

The subchannel mesh stores the connectivity of every placed assembly, so the subchannel solvers
solve a core assembly by assembly; the assemblies are not coupled.
In parallel, [SCMAssemblyPartitioner.md] places each assembly on one MPI rank, and each rank solves
its own assemblies with no communication during the solve. A core therefore runs on up to as many
ranks as it has assemblies; additional ranks receive no assembly. The core mesh must be replicated.

## Example Input File Syntax

!listing /test/tests/mesh/quad_core/core.i block=QuadSubChannelMesh language=moose


!syntax parameters /Mesh/SCMQuadCoreMeshGenerator

!syntax inputs /Mesh/SCMQuadCoreMeshGenerator

!syntax children /Mesh/SCMQuadCoreMeshGenerator
