# MFEMGlobalScalarVariable

!if! function=hasCapability('mfem')

## Overview

`MFEMGlobalScalarVariable` defines a global scalar variable: a single unknown, not associated with
any finite element space, that is solved for together with the finite element variables of an
`MFEMProblem`. Global scalar variables represent lumped quantities such as circuit currents,
terminal voltages, and Lagrange multipliers for integral constraints.

Each global scalar variable has one equation. Terms involving only global scalar variables are added
with `[ScalarKernels]`, such as [MFEMGlobalScalarMassKernel.md],
[MFEMGlobalScalarTimeDerivativeMassKernel.md] and [MFEMGlobalScalarSourceKernel.md]. Terms coupling
a global scalar variable to a finite element variable are added with kernels, such as
[MFEMDomainGlobalScalarCouplingKernel.md] and [MFEMVectorFEDomainGlobalScalarCouplingKernel.md], for
integrals over the domain, and with boundary conditions, such as
[MFEMBoundaryGlobalScalarCouplingBC.md], [MFEMVectorFEBoundaryFluxGlobalScalarCouplingBC.md] and
[MFEMVectorFEBoundaryTangentGlobalScalarCouplingBC.md], for integrals over boundaries. Their test or
trial variable is the global scalar variable.

The value of a global scalar variable is replicated on every rank, and in the solve it occupies one
block, owned by rank 0, of the monolithic system matrix. Global scalar variables require legacy
assembly, are supported in real-valued steady and transient problems, and cannot be auxiliary
variables. As the coupled systems are usually saddle point problems, such as those with Lagrange
multipliers, a direct solver such as [MFEMMUMPS.md] is typically required. A coupling over a large
part of the mesh adds a row with as many entries as the field has degrees of freedom there, all
owned by rank 0, and a column whose entries are owned by the ranks owning the corresponding field
degrees of freedom.

Global scalar variables are initialized to zero, or to the value of
[!param](/Variables/MFEMGlobalScalarVariable/initial_condition) or of a [ConstantIC.md] or
[ScalarConstantIC.md] in `[ICs]`. In transient problems a global scalar variable
holding the time derivative is added, named `d<name>_dt` unless set by
[!param](/Variables/MFEMGlobalScalarVariable/time_derivative). The value of a global scalar variable
is reported by [MFEMGlobalScalarVariableValue.md].

Declaring a MOOSE variable of the `SCALAR` family in an `MFEMProblem` creates an
`MFEMGlobalScalarVariable` only, not a MOOSE scalar variable, so MOOSE objects that act on scalar
variables, such as the [ScalarVariable.md] postprocessor, cannot be used with it.

The word `Global` distinguishes global scalar variables from scalar-valued finite element variables,
and may be omitted from the types of this object and of those above that act on global scalar
variables. For example, `MFEMScalarVariable` is an alias of `MFEMGlobalScalarVariable`, and
`MFEMScalarMassKernel` of `MFEMGlobalScalarMassKernel`.

## Example Input File Syntax

!listing test/tests/mfem/scalar_variables/lagrange_multiplier_dirichlet.i block=Variables Kernels ScalarKernels

Global scalar variables may also be declared as MOOSE variables of the `SCALAR` family, here with an
initial condition:

!listing test/tests/mfem/scalar_variables/transient_circuit.i block=Variables

!syntax parameters /Variables/MFEMGlobalScalarVariable

!syntax inputs /Variables/MFEMGlobalScalarVariable

!syntax children /Variables/MFEMGlobalScalarVariable

!if-end!

!else
!include mfem/mfem_warning.md
