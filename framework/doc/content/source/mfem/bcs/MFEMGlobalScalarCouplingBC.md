# MFEMGlobalScalarCouplingBC

!if! function=hasCapability('mfem')

## Overview

`MFEMGlobalScalarCouplingBC` couples a field variable, such as an [MFEMVariable.md], and an
[MFEMGlobalScalarVariable.md] through a linear form $l$ integrated over a boundary. Exactly one of
the test variable [!param](/BCs/MFEMGlobalScalarCouplingBC/variable) and the trial variable
[!param](/BCs/MFEMGlobalScalarCouplingBC/trial_variable) must be a global scalar variable.

When the trial variable is the global scalar variable $s$, the boundary condition adds

!equation
s \, l(v) \,\,\, \forall v \in V

to the left hand side of the equation of the field variable. When the test variable is the global
scalar variable, the boundary condition adds

!equation
l(u)

to the left hand side of the equation of the global scalar variable, where $u \in V$ is the field
trial variable. In transient problems, the trial variable may also be the time derivative of a field
or global scalar variable, given by its name, `d<name>_dt` by default.

## The linear form

The linear form is that of the integrated boundary condition in the `LinearForm` sub-block, which
may be any that contributes a linear form and no bilinear or nonlinear form. These include

| Type | $l(v)$ | Field variable |
| :- | :- | :- |
| [MFEMBoundaryIntegratedBC.md] | $(f, v)_{\partial\Omega}$ | $H^1$ conforming |
| [MFEMBoundaryNormalIntegratedBC.md] | $(\vec f \cdot \hat n, v)_{\partial\Omega}$ | $H^1$ conforming |
| [MFEMVectorBoundaryIntegratedBC.md] | $(\vec f, \vec v)_{\partial\Omega}$ | Vector-valued $H^1$ conforming |
| [MFEMVectorFEBoundaryFluxIntegratedBC.md] | $(f, \vec v \cdot \hat n)_{\partial\Omega}$ | $H(\mathrm{div})$ conforming |
| [MFEMVectorFEBoundaryTangentIntegratedBC.md] | $(\hat n \times \vec f, \vec v)_{\partial\Omega}$ | $H(\mathrm{curl})$ conforming in 3D |

where $\hat n$ is the outward facing unit normal vector on the boundary. The coefficients of the
linear form are set in the sub-block, while its variable is the field variable of the
`MFEMGlobalScalarCouplingBC`, whose [!param](/BCs/MFEMGlobalScalarCouplingBC/boundary) restricts the
integral to parts of the boundary.

!alert note title=Sign of the linear form
On its own, an integrated boundary condition adds its linear form to the right hand side of the weak
form. In an `MFEMGlobalScalarCouplingBC`, the linear form contributes to the left hand side.

## Example Input File Syntax

A pair of these boundary conditions, one in each orientation, enforces the integral constraint
$l(u) = c$ with a Lagrange multiplier, with the value $c$ set by an
[MFEMGlobalScalarSourceKernel.md].

In this example the integral of the solution `u` of a diffusion problem over the right boundary is
prescribed. The coefficient of the linear form defaults to one, so $l(u)$ is this integral. The
Lagrange multiplier is the uniform normal flux $-\partial u / \partial n$ through the boundary.

!listing test/tests/mfem/global_scalar_variables/lagrange_multiplier_boundary.i block=BCs ScalarKernels

Here the flux of an $H(\mathrm{div})$ conforming variable $\vec u$ through the right boundary is
prescribed in a grad-div problem, in which the Lagrange multiplier is the uniform value of
$-\vec\nabla \cdot \vec u$ on the boundary. In the mixed form of a conduction problem, where $\vec u$
is the current density, the same pair of boundary conditions prescribes the total current through a
terminal, and the Lagrange multiplier is the uniform terminal voltage.

!listing test/tests/mfem/global_scalar_variables/lagrange_multiplier_normal_flux.i block=BCs ScalarKernels

Here an integral of the tangential component of an $H(\mathrm{curl})$ conforming variable over the
right boundary is prescribed. In the weak form of a curl-curl problem, the boundary condition
`multiplier` takes the place of the boundary term
$(\hat n \times \vec\nabla \times \vec u, \vec v)_{\partial\Omega}$, so imposes
$\hat n \times \vec\nabla \times \vec u = s \, \hat n \times \vec f$ on the boundary.

!listing test/tests/mfem/global_scalar_variables/lagrange_multiplier_tangential.i block=BCs ScalarKernels

!syntax parameters /BCs/MFEMGlobalScalarCouplingBC

!syntax inputs /BCs/MFEMGlobalScalarCouplingBC

!syntax children /BCs/MFEMGlobalScalarCouplingBC

!if-end!

!else
!include mfem/mfem_warning.md
