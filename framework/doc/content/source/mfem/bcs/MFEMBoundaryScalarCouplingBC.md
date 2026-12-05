# MFEMBoundaryScalarCouplingBC

!if! function=hasCapability('mfem')

## Overview

Couples a scalar-valued finite element variable and an [MFEMScalarVariable.md] on a boundary.
Exactly one of the test variable [!param](/BCs/MFEMBoundaryScalarCouplingBC/variable) and the trial
variable [!param](/BCs/MFEMBoundaryScalarCouplingBC/trial_variable) must be a scalar variable.

When the trial variable is the scalar variable $s$, the boundary condition adds

!equation
s \, (f, v)_{\partial\Omega} \,\,\, \forall v \in V

to the left hand side of the equation of the finite element variable. When the test variable is
the scalar variable, the boundary condition adds

!equation
(f, u)_{\partial\Omega}

to the left hand side of the equation of the scalar variable, where $u$ is the finite element
trial variable. In both cases $u, v \in H^1$ and $f$ is a scalar coefficient. The trial variable
may be the time derivative of either variable in transient problems.

A pair of these boundary conditions, one in each orientation, enforces the integral constraint
$(f, u)_{\partial\Omega} = c$ with a Lagrange multiplier, with the value $c$ set by an
[MFEMScalarSourceKernel.md]. With $f = 1$ in a diffusion problem, the Lagrange multiplier is then
the uniform normal flux $-\partial u / \partial n$ through the boundary.

## Example Input File Syntax

!listing test/tests/mfem/scalar_variables/lagrange_multiplier_boundary.i block=BCs ScalarKernels

!syntax parameters /BCs/MFEMBoundaryScalarCouplingBC

!syntax inputs /BCs/MFEMBoundaryScalarCouplingBC

!syntax children /BCs/MFEMBoundaryScalarCouplingBC

!if-end!

!else
!include mfem/mfem_warning.md
