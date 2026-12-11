# MFEMVectorFEDomainGlobalScalarCouplingKernel

!if! function=hasCapability('mfem')

## Overview

Couples an $H(\mathrm{curl})$ or $H(\mathrm{div})$ conforming finite element variable and an
[MFEMGlobalScalarVariable.md]. Exactly one of the test variable
[!param](/Kernels/MFEMVectorFEDomainGlobalScalarCouplingKernel/variable) and the trial variable
[!param](/Kernels/MFEMVectorFEDomainGlobalScalarCouplingKernel/trial_variable) must be a global
scalar variable.

When the trial variable is the global scalar variable $s$, the kernel adds

!equation
s \, (\vec f, \vec v)_\Omega \,\,\, \forall \vec v \in V

to the left hand side of the equation of the finite element variable. When the test variable is
the global scalar variable, the kernel adds

!equation
(\vec f, \vec u)_\Omega

to the left hand side of the equation of the global scalar variable, where $\vec u$ is the finite
element trial variable and $\vec f$ is a vector coefficient. The trial variable may be the time
derivative of either variable in transient problems.

For example, let $\vec J_0$ be the current density of a coil carrying unit current. With
$\vec f = -\vec J_0$, the first form adds the source current density $s \vec J_0$ of a coil
carrying the current $s$ to the equation of a magnetic vector potential $\vec A$, negated as it is
on the left hand side. With $\vec f = \vec J_0$ and trial variable $\dot{\vec A}$, the second form
adds the voltage $(\vec J_0, \dot{\vec A})_\Omega$ induced across the coil to the equation of its
current.

## Example Input File Syntax

!listing test/tests/mfem/scalar_variables/transient_circuit.i block=Kernels

!syntax parameters /Kernels/MFEMVectorFEDomainGlobalScalarCouplingKernel

!syntax inputs /Kernels/MFEMVectorFEDomainGlobalScalarCouplingKernel

!syntax children /Kernels/MFEMVectorFEDomainGlobalScalarCouplingKernel

!if-end!

!else
!include mfem/mfem_warning.md
