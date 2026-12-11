# MFEMGlobalScalarSourceKernel

!if! function=hasCapability('mfem')

## Overview

Adds the source

!equation
f(t)

to the right hand side of the equation of an [MFEMGlobalScalarVariable.md], where $f$ is the
function [!param](/ScalarKernels/MFEMGlobalScalarSourceKernel/function) evaluated at the origin at
the time of the solve. For example, this is a source voltage in the equation of a circuit current.

## Example Input File Syntax

!listing test/tests/mfem/scalar_variables/transient_circuit.i block=Functions ScalarKernels

!syntax parameters /ScalarKernels/MFEMGlobalScalarSourceKernel

!syntax inputs /ScalarKernels/MFEMGlobalScalarSourceKernel

!syntax children /ScalarKernels/MFEMGlobalScalarSourceKernel

!if-end!

!else
!include mfem/mfem_warning.md
