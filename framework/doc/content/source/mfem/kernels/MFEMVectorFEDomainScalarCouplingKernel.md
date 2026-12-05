# MFEMVectorFEDomainScalarCouplingKernel

!if! function=hasCapability('mfem')

## Overview

Couples an $H(\mathrm{curl})$ or $H(\mathrm{div})$ conforming finite element variable and an
[MFEMScalarVariable.md]. Exactly one of
[!param](/Kernels/MFEMVectorFEDomainScalarCouplingKernel/variable), the test variable, and
[!param](/Kernels/MFEMVectorFEDomainScalarCouplingKernel/trial_variable) must be a scalar variable.

When the trial variable is the scalar variable $s$, the kernel adds

!equation
s \, (\vec f, \vec v)_\Omega \,\,\, \forall \vec v \in V

to the left hand side of the equation of the finite element variable. When the test variable is
the scalar variable, the kernel adds

!equation
(\vec f, \vec u)_\Omega

to the left hand side of the equation of the scalar variable, where $\vec u$ is the finite
element trial variable and $\vec f$ is a vector coefficient.

For example, with $\vec f$ the current density of a coil carrying unit current, the first form
adds the source current density of a coil carrying the current $s$ to the equation of a magnetic
vector potential $\vec A$, and the second form with trial variable $\partial \vec A / \partial t$
adds the electromotive force induced in the coil to the equation of its current.

## Example Input File Syntax

!listing test/tests/mfem/scalar_variables/transient_circuit.i block=Kernels

!syntax parameters /Kernels/MFEMVectorFEDomainScalarCouplingKernel

!syntax inputs /Kernels/MFEMVectorFEDomainScalarCouplingKernel

!syntax children /Kernels/MFEMVectorFEDomainScalarCouplingKernel

!if-end!

!else
!include mfem/mfem_warning.md
