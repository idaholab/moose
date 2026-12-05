# MFEMScalarMassKernel

!if! function=hasCapability('mfem')

## Overview

Adds the term

!equation
k s

to the left hand side of the equation of an [MFEMScalarVariable.md], where $s$ is the scalar
variable [!param](/ScalarKernels/MFEMScalarMassKernel/trial_variable), defaulting to the scalar
variable of the equation, and $k$ is the function
[!param](/ScalarKernels/MFEMScalarMassKernel/coefficient) of time, evaluated at the origin at the
time of the solve. For example, this is the voltage across a resistance in the equation of a
circuit current.

## Example Input File Syntax

!listing test/tests/mfem/scalar_variables/transient_circuit.i block=ScalarKernels

!syntax parameters /ScalarKernels/MFEMScalarMassKernel

!syntax inputs /ScalarKernels/MFEMScalarMassKernel

!syntax children /ScalarKernels/MFEMScalarMassKernel

!if-end!

!else
!include mfem/mfem_warning.md
