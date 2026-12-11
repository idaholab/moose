# AddMFEMGlobalScalarCouplingLinearFormAction

!if! function=hasCapability('mfem')

## Overview

Action called to add the [MFEMKernel.md] or [MFEMIntegratedBC.md] in the `LinearForm` sub-block of
an [MFEMGlobalScalarCouplingKernel.md] or [MFEMGlobalScalarCouplingBC.md], whose linear form couples
the finite element and global scalar variables of the latter.

## Example Input File Syntax

!listing test/tests/mfem/scalar_variables/lagrange_multiplier_dirichlet.i block=Kernels

!syntax parameters /Kernels/AddMFEMGlobalScalarCouplingLinearFormAction

!if-end!

!else
!include mfem/mfem_warning.md
