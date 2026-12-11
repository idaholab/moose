# MFEMWeakFormBase

!if! function=hasCapability('mfem')

## Overview

`MFEMWeakFormBase` is the base class of classes that build initialized [EquationSystem.md]
objects, through the method `createEquationSystem()`. The weak form object itself is created by
[MFEMProblem.md].

If no `MFEMWeakFormBase` object is specified by the user in an `MFEMProblem`, a single default
`MFEMWeakFormBase` derived object will be created using all kernels, global scalar kernels, boundary
conditions and constraints added in the input file. The type of the default `MFEMWeakFormBase`
derived object will be either an `MFEMWeakForm`, `MFEMComplexWeakForm`, `MFEMTimeDependentWeakForm`,
or `MFEMEigenproblemWeakForm` depending on whether the problem is real or complex, whether a steady
or transient executioner is applied, and whether the problem is solving an eigenproblem or not.

If a weak form lists any kernels, only those listed are used. If its list of kernels is omitted or
empty, all kernels added in the input file are used. The same applies separately to global scalar
kernels, boundary conditions and constraints. Global scalar kernels can only be used in an
[MFEMWeakForm.md] or [MFEMTimeDependentWeakForm.md], as complex problems and eigenproblems do not
support global scalar variables.

This class is intended to help separate out MOOSE-specific setup from the MFEM assembly of the
linear or nonlinear system used downstream in MFEM solvers.

!if-end!

!else
!include mfem/mfem_warning.md
