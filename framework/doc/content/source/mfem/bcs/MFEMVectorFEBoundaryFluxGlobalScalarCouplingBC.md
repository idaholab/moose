# MFEMVectorFEBoundaryFluxGlobalScalarCouplingBC

!if! function=hasCapability('mfem')

## Overview

Couples an $H(\mathrm{div})$ conforming finite element variable and an [MFEMGlobalScalarVariable.md]
through its normal component on a boundary. Exactly one of the test variable
[!param](/BCs/MFEMVectorFEBoundaryFluxGlobalScalarCouplingBC/variable) and the trial variable
[!param](/BCs/MFEMVectorFEBoundaryFluxGlobalScalarCouplingBC/trial_variable) must be a global scalar
variable.

When the trial variable is the global scalar variable $s$, the boundary condition adds

!equation
s \, (f, \vec v \cdot \hat n)_{\partial\Omega} \,\,\, \forall \vec v \in V

to the left hand side of the equation of the finite element variable. When the test variable is
the global scalar variable, the boundary condition adds

!equation
(f, \vec u \cdot \hat n)_{\partial\Omega}

to the left hand side of the equation of the global scalar variable, where $\vec u$ is the finite
element trial variable, $f$ is a scalar coefficient, and $\hat n$ is the outward facing unit normal
vector on the boundary. The trial variable may be the time derivative of either variable in
transient problems.

For example, with $f = 1$ and $\vec u$ a current density, the second form is the total current
through a terminal, and a pair of these boundary conditions, one in each orientation, prescribes
it with a Lagrange multiplier that acts as the uniform terminal voltage.

## Example Input File Syntax

!listing test/tests/mfem/scalar_variables/lagrange_multiplier_normal_flux.i block=BCs ScalarKernels

!syntax parameters /BCs/MFEMVectorFEBoundaryFluxGlobalScalarCouplingBC

!syntax inputs /BCs/MFEMVectorFEBoundaryFluxGlobalScalarCouplingBC

!syntax children /BCs/MFEMVectorFEBoundaryFluxGlobalScalarCouplingBC

!if-end!

!else
!include mfem/mfem_warning.md
