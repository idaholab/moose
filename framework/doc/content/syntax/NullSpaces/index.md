# NullSpaces System

The `NullSpaces` system gives the linear solver modes of the Jacobian of a nonlinear system. Each
object defines one or more modes on a set of variables of one nonlinear system. Its
[!param](/NullSpaces/FunctionNullSpace/spaces) parameter selects the spaces that the modes belong
to:

- `nullspace`: solution components that the Jacobian maps to zero, such as the constant field of
  a pure Neumann diffusion problem. The Krylov solver removes them from its iterates, so the
  update has no component in the nullspace.
- `transpose_nullspace`: residual components that no solution can produce. The Krylov solver
  removes them from the right hand side, so a singular system with an inconsistent right hand
  side has a solution.
- `near_nullspace`: modes of small energy that algebraic multigrid preconditioners, such as PETSc
  GAMG, use to build their coarse spaces. The rigid body modes of elasticity are the usual
  example.

The transpose nullspace can differ from the nullspace, for example for incompressible flow in a
cavity with Dirichlet velocity conditions everywhere. Hence [!param](/NullSpaces/FunctionNullSpace/spaces)
has no default. A mode in `nullspace` must be an exact null vector of the Jacobian. Check this
with the PETSc option `-ksp_test_null_space`.

MOOSE projects each mode onto the variables in the reference configuration. The projection is
exact for any mode in the finite element space of a variable, for example a constant for a
`MONOMIAL` or finite volume variable, or an affine field for a `LAGRANGE` variable. Variables in
a `C1` family are not supported. The mode is zero on the degrees of freedom of other variables.
MOOSE projects the modes again after the mesh changes.

The modes of all objects of a space are orthonormalized together and given to PETSc with
`MatSetNullSpace`, `MatSetTransposeNullSpace`, or `MatSetNearNullSpace`. Do not give the same
mode to one space twice.

```
[NullSpaces]
  [constant_u]
    type = FunctionNullSpace
    variables = u
    functions = 1
    spaces = 'nullspace transpose_nullspace'
  []
[]
```

PETSc removes the nullspace from the Krylov iterates only with left preconditioning. Set
`-ksp_pc_side left` for a `nullspace` object.

The `NullSpaces` system supports nonlinear systems only. It reports an error if the variables are
in a linear system, in an eigenvalue system, or in more than one nonlinear system.

## Field Split Preconditioning

A [field split preconditioner](FieldSplitPreconditioner.md) gives each split a part of the modes:

- A split gets a `nullspace` mode only if the mode is zero on every degree of freedom outside the
  split. Then the restricted mode is a null vector of the matrix of the split.
- A split gets the restriction of the `near_nullspace` modes of an object if each variable of the
  object is a variable of the split.
- A split gets no transpose nullspace. PETSc has no field split hook for it. A split needs none
  for a transpose mode that is zero outside the split: the outer solver removes that mode from
  the right hand side, so the right hand side of the split is orthogonal to it.

A split with more than one variable also gets the number of its variables as its block size, if
its degrees of freedom are numbered node by node. libMesh does this for variables that are
declared consecutively with the same finite element type and block restriction. Algebraic
multigrid needs the block size to coarsen the variables of one node together. MOOSE warns if a
split gets a near nullspace but no block size.

!syntax list /NullSpaces objects=True actions=False subsystems=False

!syntax list /NullSpaces objects=False actions=False subsystems=True

!syntax list /NullSpaces objects=False actions=True subsystems=False
