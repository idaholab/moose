# LinearForm System

!if! function=hasCapability('mfem')

The `LinearForm` sub-block of an [MFEMGlobalScalarCouplingBC.md] holds the integrated boundary
condition whose linear form couples a field variable and an [MFEMGlobalScalarVariable.md]. It is
required by boundary conditions of this type, and cannot be added to any other.

The boundary condition in the sub-block may be any [MFEMIntegratedBC.md] that contributes a linear
form and no bilinear or nonlinear form, such as an [MFEMBoundaryIntegratedBC.md]. It acts on the
field variable and boundaries of the `MFEMGlobalScalarCouplingBC`, so its own `variable` and
`boundary` parameters cannot be set. See [MFEMGlobalScalarCouplingBC.md] for the terms added and the
boundary conditions available.

!listing test/tests/mfem/global_scalar_variables/lagrange_multiplier_boundary.i block=BCs/multiplier

!syntax list /BCs/LinearForm objects=False actions=True subsystems=False

!if-end!

!else
!include mfem/mfem_warning.md
