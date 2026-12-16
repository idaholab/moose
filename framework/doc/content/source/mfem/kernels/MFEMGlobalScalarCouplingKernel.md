# MFEMGlobalScalarCouplingKernel

!if! function=hasCapability('mfem')

## Overview

`MFEMGlobalScalarCouplingKernel` couples a field variable, such as an [MFEMVariable.md], and an
[MFEMGlobalScalarVariable.md] through a linear form $l$ integrated over the domain. Exactly one of
the test variable [!param](/Kernels/MFEMGlobalScalarCouplingKernel/variable) and the trial variable
[!param](/Kernels/MFEMGlobalScalarCouplingKernel/trial_variable) must be a global scalar variable.

When the trial variable is the global scalar variable $s$, the kernel adds

!equation
s \, l(v) \,\,\, \forall v \in V

to the left hand side of the equation of the field variable. When the test variable is the global
scalar variable, the kernel adds

!equation
l(u)

to the left hand side of the equation of the global scalar variable, where $u \in V$ is the field
trial variable. In transient problems, the trial variable may also be the time derivative of a field
or global scalar variable, given by its name, `d<name>_dt` by default.

## The linear form

The linear form is that of the kernel in the `LinearForm` sub-block, which may be any kernel that
contributes a linear form and no bilinear or nonlinear form. These include

| Type | $l(v)$ | Field variable |
| :- | :- | :- |
| [MFEMDomainLFKernel.md] | $(f, v)_\Omega$ | $H^1$ or $L^2$ conforming |
| [MFEMVectorDomainLFKernel.md] | $(\vec f, \vec v)_\Omega$ | Vector-valued $H^1$ or $L^2$ conforming |
| [MFEMVectorFEDomainLFKernel.md] | $(\vec f, \vec v)_\Omega$ | $H(\mathrm{curl})$ or $H(\mathrm{div})$ conforming |

The coefficients of the linear form are set in the sub-block, while its variable is the field
variable of the `MFEMGlobalScalarCouplingKernel`, whose
[!param](/Kernels/MFEMGlobalScalarCouplingKernel/block) restricts the integral to subdomains.

!alert note title=Sign of the linear form
On its own, a kernel adds its linear form to the right hand side of the weak form. In an
`MFEMGlobalScalarCouplingKernel`, the linear form contributes to the left hand side.

## Example Input File Syntax

A pair of these kernels, one in each orientation, enforces the integral constraint $l(u) = c$ with
a Lagrange multiplier, with the value $c$ set by an [MFEMGlobalScalarSourceKernel.md]. Here the mean
of `u` over the unit square is prescribed. The coefficient of the linear form defaults to one, so
$l(u)$ is the integral of `u`:

!listing test/tests/mfem/global_scalar_variables/lagrange_multiplier_dirichlet.i block=Kernels ScalarKernels

In the next example, `A` is a magnetic vector potential $\vec A$, and `I` is the current $s$ of a
coil whose current density is $\vec J_0$ when carrying unit current. The kernel `coil_current` adds
the source current density $s \vec J_0$ to the equation of $\vec A$, with $\vec f = -\vec J_0$ as
it is on the left hand side. The kernel `emf`, whose trial variable is $\dot{\vec A}$, adds the
voltage $(\vec J_0, \dot{\vec A})_\Omega$ induced across the coil, scaled by `k`, to the equation
of its current.

!listing test/tests/mfem/global_scalar_variables/transient_circuit.i block=Kernels/coil_current Kernels/emf

!syntax parameters /Kernels/MFEMGlobalScalarCouplingKernel

!syntax inputs /Kernels/MFEMGlobalScalarCouplingKernel

!syntax children /Kernels/MFEMGlobalScalarCouplingKernel

!if-end!

!else
!include mfem/mfem_warning.md
