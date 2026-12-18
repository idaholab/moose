# MooseVariableLinearFVReal

## Overview

This variable is used for finite volume simulations where a linear system is solved
with the following form:

!equation
A\vec{x} = \vec{b}~,

where $\vec{x}$ is the vector containing the degrees of freedom for the declared variable,
while $A$ and $\vec{b}$ are the corresponding system matrix and right hand side, respectively.

!alert note
This variable can only be used with linear systems and cannot be used for systems which need
Jacobian and residual evaluations, such as nonlinear systems being solved by Newton or
quasi-Newton methods.

Similarly to [MooseVariableFV.md], this variable describes a field which has been discretized
using the cell-centered finite volume method and can be evaluated using the
[functor system in MOOSE](Functors/index.md).

## Time derivative

The time derivative of the variable is available through the functor `dot()`. In a cell it is
built from the same discrete operator [LinearFVTimeDerivative.md] assembles, so that it carries
the order of the time integrator. On an internal face the two adjacent cell time derivatives are
interpolated like the values. On a boundary face, where the boundary condition writes the face
value as $u_f = m\,u_C + r$ with $u_C$ the adjacent cell value, the face time derivative is taken
as $m\,\partial u_C/\partial t$.

!alert note
The time derivative of $r$ is not included, as in [MooseVariableFV.md], which returns zero on a
Dirichlet face. The face time derivative is therefore incomplete wherever the boundary data change
in time, for instance a Dirichlet value given by a time dependent function, and where a two-term
expansion carries the time variation of the cell gradient.


## Example Input File Syntax

To create a `MooseLinearVariableFVReal`, users can do the following in their
input files:

```
[Variables]
  [v]
    type = MooseLinearVariableFVReal
  []
[]
```

Note that unlike the case of finite element variables, the user needs to
explicitly define the type of the variable.

!syntax parameters /Variables/MooseLinearVariableFVReal

!syntax inputs /Variables/MooseLinearVariableFVReal

!syntax children /Variables/MooseLinearVariableFVReal
