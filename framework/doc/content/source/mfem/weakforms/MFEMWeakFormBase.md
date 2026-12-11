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

A weak form that lists its kernels, boundary conditions or constraints uses only those listed,
and otherwise uses all of that kind. Global scalar kernels define the equations of global scalar
variables, as kernels define those of finite element variables, so a weak form that lists its
kernels and involves an [MFEMGlobalScalarVariable.md] must also list its global scalar kernels.

This class is intended to help separate out MOOSE-specific setup from the MFEM assembly of the
linear or nonlinear system used downstream in MFEM solvers.

!if-end!

!else
!include mfem/mfem_warning.md
