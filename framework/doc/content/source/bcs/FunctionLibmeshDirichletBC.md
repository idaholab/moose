# FunctionLibmeshDirichletBC

## Description

`FunctionLibmeshDirichletBC` imposes the essential boundary condition $u = g(t, \vec{x})$ through
libMesh, where $g$ is the MOOSE [Function](syntax/Functions/index.md) named by
[!param](/BCs/FunctionLibmeshDirichletBC/function). libMesh projects $g$ to compute the boundary
degree of freedom values. [LibmeshDirichletBC](LibmeshDirichletBC.md) describes this projection
and how it differs from the nodal assignment of [FunctionDirichletBC](FunctionDirichletBC.md).

Before each nonlinear solve, MOOSE has libMesh project $g$ again, at the time of that solve. For a
multi-stage time integrator, each stage solve uses the time of that stage. A time integrator that
does not use the nonlinear solver, such as [ExplicitSSPRungeKutta](ExplicitSSPRungeKutta.md),
projects $g$ in each stage at the time of the solution that the stage computes.

The projection of the $g$ [!param](/BCs/FunctionLibmeshDirichletBC/function), depending on the type
of the function, may use postprocessor and scalar variables. The values of these quantities used at
the time of projection will correspond to a pre-solve execution point. That pre-solve execution
point will include the values from `TIMESTEP_BEGIN` execution, and obviously values from previous
timestep execution (such as `TIMESTEP_END`). The projected values do not change during the solve, so
the Dirichlet constraint does not follow a value that changes during the solve, such as a
postprocessor executed on `NONLINEAR` or a nonlinear scalar variable.

The [!param](/BCs/FunctionLibmeshDirichletBC/boundary) parameter must name sidesets, because the
projection integrates over element sides. An eigen variable in an eigenvalue problem
can't use this boundary condition. Use [LibmeshDirichletBC](LibmeshDirichletBC.md) with a zero
[!param](/BCs/LibmeshDirichletBC/value) instead.

## Example Input Syntax

In this example, Laplace's equation is solved for a second-order HIERARCHIC variable `u` over three
time steps, with [!param](/BCs/FunctionLibmeshDirichletBC/function) set to $g = t + x$ on every side
of the unit square. This $g$ satisfies Laplace's equation, so it is also the exact solution. The
discrete solution should match it to round-off at each time step.

!listing test/tests/bcs/libmesh_dirichlet_bc/function_libmesh_dirichlet_bc.i block=BCs

!syntax parameters /BCs/FunctionLibmeshDirichletBC

!syntax inputs /BCs/FunctionLibmeshDirichletBC

!syntax children /BCs/FunctionLibmeshDirichletBC
