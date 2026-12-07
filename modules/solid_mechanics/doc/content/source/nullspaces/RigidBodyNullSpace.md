# RigidBodyNullSpace

!syntax description /NullSpaces/RigidBodyNullSpace

## Description

`RigidBodyNullSpace` defines the rigid body modes of the displacements in
[!param](/NullSpaces/RigidBodyNullSpace/displacements). A rigid body mode moves the body without
strain, so the stiffness matrix maps it to zero. The modes are evaluated in the reference
configuration. The number of displacements must equal the mesh dimension, and the displacements
must be listed in coordinate order.

The modes depend on the coordinate system:

- Cartesian: the translations along each coordinate direction and the rotations in each
  coordinate plane, which gives three modes in 2D and six in 3D. The rotation in the plane of
  coordinates $a$ and $b$ is

  \begin{equation}
  u_a = -(x_b - c_b), \qquad u_b = x_a - c_a,
  \end{equation}

  where $\mathbf{c}$ is the mean position of the nodes of the displacements. Rotations about
  $\mathbf{c}$ keep the modes well conditioned for a body far from the origin.
- Axisymmetric (`RZ`): one mode, the translation along the axis. A radial translation strains the
  body in the hoop direction.
- Spherical coordinates have no rigid body modes, and the object reports an error. It also
  reports an error for general axisymmetric coordinate axes or for displacements on subdomains
  with different coordinate systems.

Use `spaces = near_nullspace` to help algebraic multigrid preconditioners, such as PETSc GAMG,
build coarse spaces for elasticity. The `rigid_body_near_null_space` parameter of the
[QuasiStatic Physics](syntax/Physics/SolidMechanics/QuasiStatic/index.md) adds this object for its
displacements. Use `spaces = 'nullspace transpose_nullspace'` for a body without Dirichlet
conditions, whose stiffness matrix is singular. See the
[NullSpaces system page](syntax/NullSpaces/index.md) for the spaces and for field split
preconditioning.

## Example Input Syntax

In this example, a field split block holds the three displacements. It gets the rigid body modes
as its near nullspace and the block size three for GAMG.

!listing modules/solid_mechanics/test/tests/near_null_space/field_split.i block=NullSpaces Preconditioning

In this example, a plate has balanced tractions and no Dirichlet conditions. The rigid body modes
span the nullspace and the transpose nullspace of the stiffness matrix.

!listing modules/solid_mechanics/test/tests/near_null_space/pure_traction.i block=NullSpaces

!syntax parameters /NullSpaces/RigidBodyNullSpace

!syntax inputs /NullSpaces/RigidBodyNullSpace

!syntax children /NullSpaces/RigidBodyNullSpace
