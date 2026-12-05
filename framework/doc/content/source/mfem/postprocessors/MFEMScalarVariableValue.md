# MFEMScalarVariableValue

!if! function=hasCapability('mfem')

## Overview

Reports the value of an [MFEMScalarVariable.md].

## Example Input File Syntax

!listing test/tests/mfem/scalar_variables/transient_circuit.i block=Postprocessors

!syntax parameters /Postprocessors/MFEMScalarVariableValue

!syntax inputs /Postprocessors/MFEMScalarVariableValue

!syntax children /Postprocessors/MFEMScalarVariableValue

!if-end!

!else
!include mfem/mfem_warning.md
