# MFEMScalarVariable

!if! function=hasCapability('mfem')

## Overview

`MFEMScalarVariable` defines a scalar variable: a single global unknown, not associated with any
finite element space, that is solved for together with the finite element variables of an
`MFEMProblem`. Scalar variables represent lumped quantities such as circuit currents, terminal
voltages, and Lagrange multipliers for integral constraints.

Each scalar variable has one equation. Terms involving only scalar variables are added with
`[ScalarKernels]`, such as [MFEMScalarMassKernel.md], [MFEMScalarTimeDerivativeMassKernel.md] and
[MFEMScalarSourceKernel.md]. Terms coupling a scalar variable to a finite element variable are added
with kernels, such as [MFEMDomainScalarCouplingKernel.md] and
[MFEMVectorFEDomainScalarCouplingKernel.md], for integrals over the domain, and with boundary
conditions, such as [MFEMBoundaryScalarCouplingBC.md],
[MFEMVectorFEBoundaryFluxScalarCouplingBC.md] and [MFEMVectorFEBoundaryTangentScalarCouplingBC.md],
for integrals over boundaries. Their test or trial variable is the scalar variable.

The value of a scalar variable is replicated on every rank, and in the solve it occupies one
block, owned by rank 0, of the monolithic system matrix. Scalar variables require legacy
assembly, and are supported in real-valued steady and transient problems. As the coupled systems
are usually saddle point problems, such as those with Lagrange multipliers, a direct solver such
as [MFEMMUMPS.md] is typically required. A coupling over a large part of the mesh adds a row
with as many entries as the field has degrees of freedom there, all owned by rank 0, and a
column whose entries are owned by the ranks owning the corresponding field degrees of freedom.

Scalar variables are initialized to zero, or to the value of
[!param](/Variables/MFEMScalarVariable/initial_condition) or of a [ConstantIC.md] or
[ScalarConstantIC.md] in `[ICs]`. In transient problems a scalar variable
holding the time derivative is added, named `d<name>_dt` unless set by
[!param](/Variables/MFEMScalarVariable/time_derivative). The value of a scalar variable is reported
by [MFEMScalarVariableValue.md].

Declaring a MOOSE variable of the `SCALAR` family in an `MFEMProblem` creates an
`MFEMScalarVariable` only, not a MOOSE scalar variable, so MOOSE objects that act on scalar
variables, such as the [ScalarVariable.md] postprocessor, cannot be used with it.

## Example Input File Syntax

!listing test/tests/mfem/scalar_variables/lagrange_multiplier_dirichlet.i block=Variables Kernels ScalarKernels

Scalar variables may also be declared as MOOSE variables of the `SCALAR` family, here with an
initial condition:

!listing test/tests/mfem/scalar_variables/transient_circuit.i block=Variables

!syntax parameters /Variables/MFEMScalarVariable

!syntax inputs /Variables/MFEMScalarVariable

!syntax children /Variables/MFEMScalarVariable

!if-end!

!else
!include mfem/mfem_warning.md
