# MFEMGlobalScalarVariableValue

!if! function=hasCapability('mfem')

## Overview

Reports the value of an [MFEMGlobalScalarVariable.md].

## Example Input File Syntax

!listing test/tests/mfem/global_scalar_variables/transient_circuit.i block=Postprocessors

!syntax parameters /Postprocessors/MFEMGlobalScalarVariableValue

!syntax inputs /Postprocessors/MFEMGlobalScalarVariableValue

!syntax children /Postprocessors/MFEMGlobalScalarVariableValue

!if-end!

!else
!include mfem/mfem_warning.md
