# MFEMWeakForm

!if! function=hasCapability('mfem')

## Overview

The `MFEMWeakForm` is a MOOSE object responsible for the construction of an initialised MFEM
[EquationSystem.md], based on the set of kernels, global scalar kernels and
boundary conditions provided by the user. If no `MFEMWeakFormBase` object is specified by the user
in a real problem using an `MFEMSteady` executioner, a default `MFEMWeakForm` object will
be created to set up an `EquationSystem` using all kernels, global scalar kernels and boundary
conditions added in the input file. See [MFEMWeakFormBase.md] for how the objects to use are listed.

## Example Input File Syntax

!listing test/tests/mfem/weakforms/steady_weakform.i block=WeakForms

!syntax parameters /WeakForms/MFEMWeakForm

!syntax inputs /WeakForms/MFEMWeakForm

!syntax children /WeakForms/MFEMWeakForm

!if-end!

!else
!include mfem/mfem_warning.md
