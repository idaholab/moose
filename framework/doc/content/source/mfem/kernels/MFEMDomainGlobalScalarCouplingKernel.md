# MFEMDomainGlobalScalarCouplingKernel

!if! function=hasCapability('mfem')

## Overview

Couples a scalar-valued finite element variable and an [MFEMGlobalScalarVariable.md]. Exactly one of
the test variable [!param](/Kernels/MFEMDomainGlobalScalarCouplingKernel/variable) and the trial
variable [!param](/Kernels/MFEMDomainGlobalScalarCouplingKernel/trial_variable) must be a global
scalar variable.

When the trial variable is the global scalar variable $s$, the kernel adds

!equation
s \, (f, v)_\Omega \,\,\, \forall v \in V

to the left hand side of the equation of the finite element variable. When the test variable is
the global scalar variable, the kernel adds

!equation
(f, u)_\Omega

to the left hand side of the equation of the global scalar variable, where $u$ is the finite element
trial variable. In both cases $u, v \in H^1$ or $L^2$ and $f$ is a scalar coefficient.

A pair of these kernels, one in each orientation, enforces the integral constraint
$(f, u)_\Omega = c$ with a Lagrange multiplier, with the value $c$ set by an
[MFEMGlobalScalarSourceKernel.md]. The trial variable may be the time derivative of either variable
in transient problems.

## Example Input File Syntax

!listing test/tests/mfem/scalar_variables/lagrange_multiplier_dirichlet.i block=Kernels ScalarKernels

!syntax parameters /Kernels/MFEMDomainGlobalScalarCouplingKernel

!syntax inputs /Kernels/MFEMDomainGlobalScalarCouplingKernel

!syntax children /Kernels/MFEMDomainGlobalScalarCouplingKernel

!if-end!

!else
!include mfem/mfem_warning.md
