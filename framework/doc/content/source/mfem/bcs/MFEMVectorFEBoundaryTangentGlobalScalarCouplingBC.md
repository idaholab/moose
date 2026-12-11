# MFEMVectorFEBoundaryTangentGlobalScalarCouplingBC

!if! function=hasCapability('mfem')

## Overview

Couples an $H(\mathrm{curl})$ conforming finite element variable in 3D and an
[MFEMGlobalScalarVariable.md] through its tangential component on a boundary. Exactly one of the
test variable [!param](/BCs/MFEMVectorFEBoundaryTangentGlobalScalarCouplingBC/variable) and the
trial variable [!param](/BCs/MFEMVectorFEBoundaryTangentGlobalScalarCouplingBC/trial_variable) must
be a global scalar variable.

When the trial variable is the global scalar variable $s$, the boundary condition adds

!equation
s \, (\hat n \times \vec f, \vec v)_{\partial\Omega} \,\,\, \forall \vec v \in V

to the left hand side of the equation of the finite element variable. When the test variable is
the global scalar variable, the boundary condition adds

!equation
(\hat n \times \vec f, \vec u)_{\partial\Omega}

to the left hand side of the equation of the global scalar variable, where $\vec u$ is the finite
element trial variable, $\vec f$ is a vector coefficient, and $\hat n$ is the outward facing unit
normal vector on the boundary. The trial variable may be the time derivative of either variable in
transient problems.

In the weak form of a curl-curl problem, the first form takes the place of the boundary term
$(\hat n \times \nabla \times \vec u, \vec v)_{\partial\Omega}$, so imposes
$\hat n \times \nabla \times \vec u = s \, \hat n \times \vec f$ on the boundary. A pair of
these boundary conditions, one in each orientation, then enforces a constraint on the tangential
component of the finite element variable with a Lagrange multiplier.

## Example Input File Syntax

!listing test/tests/mfem/scalar_variables/lagrange_multiplier_tangential.i block=BCs ScalarKernels

!syntax parameters /BCs/MFEMVectorFEBoundaryTangentGlobalScalarCouplingBC

!syntax inputs /BCs/MFEMVectorFEBoundaryTangentGlobalScalarCouplingBC

!syntax children /BCs/MFEMVectorFEBoundaryTangentGlobalScalarCouplingBC

!if-end!

!else
!include mfem/mfem_warning.md
