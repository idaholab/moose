# LinearForm System

!if! function=hasCapability('mfem')

The `LinearForm` sub-block of an [MFEMGlobalScalarCouplingKernel.md] holds the kernel whose linear
form couples a field variable and an [MFEMGlobalScalarVariable.md]. It is required by kernels of
this type, and cannot be added to any other.

The kernel in the sub-block may be any [MFEMKernel.md] that contributes a linear form and no
bilinear or nonlinear form, such as an [MFEMDomainLFKernel.md]. It acts on the field variable and
subdomains of the `MFEMGlobalScalarCouplingKernel`, so its own `variable` and `block` parameters
cannot be set. See [MFEMGlobalScalarCouplingKernel.md] for the terms added and the kernels
available.

!listing test/tests/mfem/global_scalar_variables/lagrange_multiplier_dirichlet.i block=Kernels/multiplier

!syntax list /Kernels/LinearForm objects=False actions=True subsystems=False

!if-end!

!else
!include mfem/mfem_warning.md
