# FunctionNullSpace

!syntax description /NullSpaces/FunctionNullSpace

## Description

`FunctionNullSpace` defines one mode. [!param](/NullSpaces/FunctionNullSpace/functions) gives the
value of the mode on each variable in [!param](/NullSpaces/FunctionNullSpace/variables), in the
same order. The two lists must have the same length. A number gives a constant function. MOOSE
evaluates the functions at time zero and projects them onto the variables, as described on the
[NullSpaces system page](syntax/NullSpaces/index.md).

## Example Input Syntax

In this example, `u` solves a pure Neumann diffusion problem, so the constant field of `u` is in
the nullspace and the transpose nullspace of the Jacobian. The source has a nonzero mean, so the
right hand side is not in the range of the Jacobian. The linear solver removes the constant from
the solution update and from the right hand side. The variable `w` has Dirichlet conditions, so
the mode is zero on `w`.

!listing test/tests/executioners/nullspace/constant_null_space.i block=NullSpaces

In this example, the nullspace of a 1D Helmholtz operator is its first eigenfunction, which a
parsed function gives.

!listing test/tests/executioners/nullspace/singular.i block=NullSpaces Functions

!syntax parameters /NullSpaces/FunctionNullSpace

!syntax inputs /NullSpaces/FunctionNullSpace

!syntax children /NullSpaces/FunctionNullSpace
