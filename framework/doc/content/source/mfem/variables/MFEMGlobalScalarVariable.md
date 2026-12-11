# MFEMGlobalScalarVariable

!if! function=hasCapability('mfem')

## Overview

`MFEMGlobalScalarVariable` defines a global scalar variable: a single unknown, not associated with
any finite element space, that is solved for together with the field variables of an
[MFEMProblem.md]. Field variables are those defined on a finite element space, such as
[MFEMVariable.md] objects. Global scalar variables represent lumped quantities such as circuit
currents, terminal voltages, and Lagrange multipliers for integral constraints.

Each global scalar variable solved for has one equation, to which at least one term must be added.
The variable, or its time derivative, must also appear in at least one equation, and any field
variable coupled to it must be solved for in the same equation system. A global scalar variable that
no kernel or boundary condition refers to is not solved for and keeps its initial value; no error is
reported.

Terms involving only global scalar variables are added with `[ScalarKernels]`, such as
[MFEMGlobalScalarMassKernel.md], [MFEMGlobalScalarTimeDerivativeMassKernel.md] and
[MFEMGlobalScalarSourceKernel.md]. Terms coupling a global scalar variable to a field variable are
added with an [MFEMGlobalScalarCouplingKernel.md] for integrals over the domain, and with an
[MFEMGlobalScalarCouplingBC.md] for integrals over boundaries. Their test or trial variable is the
global scalar variable, and they hold the kernel or integrated boundary condition whose linear form
couples the two variables.

The value of a global scalar variable is replicated on every rank. In the solve, it adds one row,
owned by rank 0, and one column to the monolithic system matrix, as described in
[EquationSystem.md]. Global scalar variables require legacy assembly, are supported in real-valued
steady and transient problems, and cannot be auxiliary variables. Systems with Lagrange multipliers
are saddle point problems, for which a direct solver such as [MFEMMUMPS.md] is typically required. A
coupling over a large part of the mesh adds a row with as many entries as the field variable has
degrees of freedom there, all owned by rank 0, and a column whose entries are owned by the ranks
owning the corresponding degrees of freedom of the field variable.

Global scalar variables are initialized to zero, or to the value of
[!param](/Variables/MFEMGlobalScalarVariable/initial_condition) or of a [ConstantIC.md] or
[ScalarConstantIC.md] in `[ICs]`. In transient problems a global scalar variable holding the time
derivative is added, named `d<name>_dt` unless set by
[!param](/Variables/MFEMGlobalScalarVariable/time_derivative). The value of a global scalar variable
is reported by [MFEMGlobalScalarVariableValue.md].

Declaring a MOOSE variable of the `SCALAR` family in an `MFEMProblem` creates an
`MFEMGlobalScalarVariable` only, not a MOOSE scalar variable, so MOOSE objects that act on scalar
variables, such as the [ScalarVariable.md] postprocessor, cannot be used with it. Its `order` must
be `FIRST`, as a global scalar variable has a single component.

The word `Global` distinguishes global scalar variables from scalar-valued field variables, and may
be omitted from the types of this object and of those above that act on global scalar variables. For
example, `MFEMScalarVariable` is an alias of `MFEMGlobalScalarVariable`, and `MFEMScalarMassKernel`
of `MFEMGlobalScalarMassKernel`.

## Example Input File Syntax

!listing test/tests/mfem/global_scalar_variables/lagrange_multiplier_dirichlet.i block=Variables Kernels ScalarKernels

Global scalar variables may also be declared as MOOSE variables of the `SCALAR` family, here with an
initial condition:

!listing test/tests/mfem/global_scalar_variables/transient_circuit.i block=Variables

!syntax parameters /Variables/MFEMGlobalScalarVariable

!syntax inputs /Variables/MFEMGlobalScalarVariable

!syntax children /Variables/MFEMGlobalScalarVariable

!if-end!

!else
!include mfem/mfem_warning.md
