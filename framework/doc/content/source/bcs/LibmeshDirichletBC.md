# LibmeshDirichletBC

## Description

`LibmeshDirichletBC` imposes the essential boundary condition $u = g$ for a constant $g$ through
libMesh. libMesh computes the boundary degree of freedom values from $g$. It sets each vertex value
to $g$. With the vertex values fixed, it then computes the remaining degree of
freedom values on each boundary edge by an $L^2$ projection of $g$ onto the edge. In 3D, it then
does the same for each boundary face. The results are coefficients in the basis of the variable.

[DirichletBC](DirichletBC.md) instead sets the first degree of freedom at each boundary node to
$g$. That is correct only when the degree of freedom equals the solution at the node. A LAGRANGE
shape function is one at its own node and zero at every other node, so each LAGRANGE degree of
freedom equals the solution at its node. For LAGRANGE, the two objects give the same result.

A HIERARCHIC basis above first order keeps the first-order shape functions and adds higher-order
shape functions on the edges. The first-order shape functions are not zero at a mid-edge node. So
the solution at that node is the sum of the vertex contributions and the edge contributions, and an
edge degree of freedom does not equal the solution there. For a constant $g$, the vertex
contributions already equal $g$, so the correct edge degrees of freedom are zero. `DirichletBC`
sets the first of them to $g$. At third order and above, a mid-edge node has more than one degree
of freedom, and `DirichletBC` leaves the others free.

A boundary degree of freedom that adaptivity (a hanging node) or a periodic boundary already
constrains keeps that constraint.

Users cannot enable or disable this boundary condition during a run.

The [!param](/BCs/LibmeshDirichletBC/boundary) parameter must name sidesets, because the projection
integrates over element sides.

The variable must use a finite element family with C0 continuity, such as LAGRANGE or HIERARCHIC.
In an eigenvalue problem, [!param](/BCs/LibmeshDirichletBC/value) must be zero. This object always computes its
Dirichlet values on the undisplaced mesh, just as the classic MOOSE nodal `DirichletBC` objects do.

## Example Input Syntax

In this example, Laplace's equation is solved for a second-order HIERARCHIC variable `u` with
[!param](/BCs/LibmeshDirichletBC/value) set to 1 on every side of the unit square listed in
[!param](/BCs/LibmeshDirichletBC/boundary). The exact solution is $u = 1$. The discrete solution
matches it to round-off. A nodal `DirichletBC` does not match it on this basis.

!listing test/tests/bcs/libmesh_dirichlet_bc/libmesh_dirichlet_bc.i block=BCs

!syntax parameters /BCs/LibmeshDirichletBC

!syntax inputs /BCs/LibmeshDirichletBC

!syntax children /BCs/LibmeshDirichletBC
