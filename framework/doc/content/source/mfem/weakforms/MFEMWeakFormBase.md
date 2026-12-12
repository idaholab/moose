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

If a weak form lists any kernels, only those listed are used. If its list of kernels is omitted, all
kernels added in the input file are used, and if the list is set to be empty, none are. The same
applies separately to global scalar kernels, boundary conditions and constraints. In a problem with
several weak forms, an empty list keeps objects acting on variables that a weak form does not solve
for out of it. A weak form that does not solve for the global scalar variables must set an empty
list of global scalar kernels, as these would otherwise add the equations of the global scalar
variables to it too. Global scalar kernels can only be used in an [MFEMWeakForm.md] or
[MFEMTimeDependentWeakForm.md], as complex problems and eigenproblems do not support global scalar
variables.

This class is intended to help separate out MOOSE-specific setup from the MFEM assembly of the
linear or nonlinear system used downstream in MFEM solvers.

!if-end!

!else
!include mfem/mfem_warning.md
