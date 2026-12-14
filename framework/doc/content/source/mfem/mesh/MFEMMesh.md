# MFEMMesh

!if! function=hasCapability('mfem')

## Summary

Abstract base class shared by the MFEM-backed mesh types.

## Overview

`MFEMMesh` holds the `mfem::ParMesh` used by an [MFEMProblem.md] and implements the operations
common to all MFEM-backed meshes: refinement, reordering, partitioning, displacement, and
recovery. It is not used directly; the concrete mesh types are [MFEMFileMesh.md], which reads a
mesh from file, and [MFEMMeshGeneratorMesh.md], which receives the mesh produced by a chain of
MFEM mesh generators.

As MOOSE checks for the existence of a libMesh MOOSE mesh at various points during setup,
`MFEMMesh` also builds a small libMesh placeholder mesh alongside the MFEM mesh. This placeholder
is not the simulation mesh; all MFEM objects should access the `mfem::ParMesh` via the
`getMFEMParMesh()` accessor as needed.

## Periodic meshes

`MFEMMesh` makes a mesh periodic by identifying boundary vertices that the declared discrete
symmetries map onto each other, as described in [MFEMTopology.md] and [DiscreteSymmetry.md]. Each
entry of [!param](/Mesh/MFEMFileMesh/lattice_vectors) declares a translation, with one component per
spatial dimension of the mesh. Each entry of [!param](/Mesh/MFEMFileMesh/rotational_symmetry_axes)
declares a rotation by $2\pi/n$ about that axis through the origin, where $n$ is the matching entry
of [!param](/Mesh/MFEMFileMesh/rotational_symmetry_orders). Axes always have three components; a
mesh of spatial dimension 2 is rotated in the $xy$-plane, so its axes must be along $z$. Only
vertices of boundary elements are candidates, so both boundaries of each periodic pair must be
sidesets of the mesh, and a symmetry that pairs no vertices is an error.

Identifying vertices does not rotate vector components. A rotational symmetry is therefore
supported for scalar, ND and RT finite element spaces, but not for vector H1 spaces, whose
Cartesian components would be equated across the periodic boundaries. Mesh displacement is not
supported on periodic meshes.

!if-end!

!else
!include mfem/mfem_warning.md
