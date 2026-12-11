# SCMTriCoreMeshGenerator

!syntax description /Mesh/SCMTriCoreMeshGenerator

## Overview

!! Intentional comment to provide extra spacing

This mesh generator places triangular-lattice subchannel assemblies on a hexagonal core lattice and
merges them into one mesh. The assemblies are not connected: there are no inter-assembly gaps and no
crossflow between assemblies. [SCMQuadCoreMeshGenerator.md] is the square-lattice counterpart.

Each entry of [!param](/Mesh/SCMTriCoreMeshGenerator/inputs) is an
[SCMTriAssemblyMeshGenerator.md] or an [SCMTriDuctMeshGenerator.md] for a 1D subchannel core
mesh, or an [SCMTriVisualizationAssemblyMeshGenerator.md] for a 3D visualization core mesh. In a 3D
visualization assembly mesh, each subchannel and pin is meshed in 3D with prism elements. Such a
mesh is used only to visualize results: the SCM solution is computed on the 1D mesh and copied onto
the 3D mesh with [SCMSolutionTransfer.md], as in the single-assembly example
`examples/MultiApp/fuel_assembly.i`. A 3D visualization core built with the same pattern and pitch
as a 1D core places each 3D assembly over the 1D assembly with the same index.

Each assembly is generated centered at the origin and is translated so that its center lies on its lattice position. The
inputs may differ in size and number of pins, as long as no two placed assemblies overlap. The
overlap check is exact for the hexagonal ducts, and ducts that exactly touch are allowed. The duct
of an assembly is the hexagon of its `flat_to_flat` size whether or not an
[SCMTriDuctMeshGenerator.md] builds a duct mesh for it, so the check applies equally to assemblies
with and without a duct mesh.

[!param](/Mesh/SCMTriCoreMeshGenerator/pattern) uses the row syntax of `PatternedHexMeshGenerator`:
each entry is an index into [!param](/Mesh/SCMTriCoreMeshGenerator/inputs), and `-1` marks an empty
position. Subchannel assemblies have a duct corner on the $+x$ axis, so each pattern row is placed as
a column of assemblies. Row $i$ is the $i$-th column from $-x$, and the entries of a row are placed
from $-y$ to $+y$. Neighboring positions are
[!param](/Mesh/SCMTriCoreMeshGenerator/assembly_pitch) apart.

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

!listing /test/tests/mesh/tri_core/core.i block=TriSubChannelMesh language=moose


!syntax parameters /Mesh/SCMTriCoreMeshGenerator

!syntax inputs /Mesh/SCMTriCoreMeshGenerator

!syntax children /Mesh/SCMTriCoreMeshGenerator
