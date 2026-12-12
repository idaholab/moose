# MFEMGlobalScalarTimeDerivativeMassKernel

!if! function=hasCapability('mfem')

## Overview

Adds the term

!equation
k \dot{s}

to the left hand side of the equation of an [MFEMGlobalScalarVariable.md], where $s$ is the global
scalar variable [!param](/ScalarKernels/MFEMGlobalScalarTimeDerivativeMassKernel/trial_variable),
defaulting to the global scalar variable of the equation, and $k$ is the scalar coefficient
[!param](/ScalarKernels/MFEMGlobalScalarTimeDerivativeMassKernel/coefficient). For example, this is
the voltage across an inductance in the equation of a circuit current.

The coefficient must be a number, function or postprocessor, or a material property defined by one
of these without block restriction. Functions are evaluated at the origin and, in transient
problems, at the end of the timestep. Field variables, block-restricted material properties and
[MFEMParsedFunction.md] objects cannot be used, as they are evaluated in a mesh element, which a
global scalar variable does not have. Use a [ParsedFunction](MooseParsedFunction.md) to combine
functions and postprocessors instead.

## Example Input File Syntax

!listing test/tests/mfem/global_scalar_variables/transient_circuit.i block=ScalarKernels

!syntax parameters /ScalarKernels/MFEMGlobalScalarTimeDerivativeMassKernel

!syntax inputs /ScalarKernels/MFEMGlobalScalarTimeDerivativeMassKernel

!syntax children /ScalarKernels/MFEMGlobalScalarTimeDerivativeMassKernel

!if-end!

!else
!include mfem/mfem_warning.md
