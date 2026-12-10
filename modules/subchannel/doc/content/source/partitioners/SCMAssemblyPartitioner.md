# SCMAssemblyPartitioner

!syntax description /Mesh/Partitioner/SCMAssemblyPartitioner

The `TriSubChannelMesh` and `QuadSubChannelMesh` blocks add this partitioner by default. It assigns
every element of an assembly of an SCM core to one MPI rank, so that the rank solves the assembly
without communication. The assemblies are identified by the `assembly_id` extra element integer that
[SCMTriCoreMeshGenerator.md] and [SCMQuadCoreMeshGenerator.md] set.

The assemblies are assigned largest first, by element count, each to the rank with the fewest
elements so far. Running with more ranks than assemblies leaves the extra ranks without an assembly.
A mesh without the `assembly_id` integer is a single assembly and is placed on rank 0.

!syntax parameters /Mesh/Partitioner/SCMAssemblyPartitioner

!syntax inputs /Mesh/Partitioner/SCMAssemblyPartitioner

!syntax children /Mesh/Partitioner/SCMAssemblyPartitioner
