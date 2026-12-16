# AddMFEMGlobalScalarCouplingLinearFormAction

!if! function=hasCapability('mfem')

## Overview

Action called to add the [MFEMKernel.md] or [MFEMIntegratedBC.md] in the `LinearForm` sub-block of
an [MFEMGlobalScalarCouplingKernel.md] or [MFEMGlobalScalarCouplingBC.md]. Its linear form couples
the field and global scalar variables of the object containing the sub-block.

## Example Input File Syntax

For the `LinearForm` sub-block of a kernel:

!listing test/tests/mfem/global_scalar_variables/lagrange_multiplier_dirichlet.i block=Kernels

For the `LinearForm` sub-block of a boundary condition:

!listing test/tests/mfem/global_scalar_variables/lagrange_multiplier_boundary.i block=BCs

!syntax parameters /Kernels/LinearForm/AddMFEMGlobalScalarCouplingLinearFormAction

!if-end!

!else
!include mfem/mfem_warning.md
