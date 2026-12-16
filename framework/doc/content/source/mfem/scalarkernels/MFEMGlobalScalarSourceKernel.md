# MFEMGlobalScalarSourceKernel

!if! function=hasCapability('mfem')

## Overview

Adds the source

!equation
f

to the right hand side of the equation of an [MFEMGlobalScalarVariable.md], where $f$ is the
scalar coefficient [!param](/ScalarKernels/MFEMGlobalScalarSourceKernel/coefficient). For example,
this is a source voltage in the equation of a circuit current.

The coefficient must be a number, function or postprocessor, or a material property defined by one
of these without block restriction. Functions are evaluated at the origin and, in transient
problems, at the end of the timestep. Field variables, block-restricted material properties and
[MFEMParsedFunction.md] objects cannot be used, as they are evaluated in a mesh element, which a
global scalar variable does not have. Use a [ParsedFunction](MooseParsedFunction.md) to combine
functions and postprocessors instead.

## Example Input File Syntax

!listing test/tests/mfem/global_scalar_variables/transient_circuit.i block=Functions ScalarKernels

!syntax parameters /ScalarKernels/MFEMGlobalScalarSourceKernel

!syntax inputs /ScalarKernels/MFEMGlobalScalarSourceKernel

!syntax children /ScalarKernels/MFEMGlobalScalarSourceKernel

!if-end!

!else
!include mfem/mfem_warning.md
