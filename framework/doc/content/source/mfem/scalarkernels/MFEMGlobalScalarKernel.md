# MFEMGlobalScalarKernel

!if! function=hasCapability('mfem')

## Summary

Base class for kernels adding terms that involve only global scalar variables to the equation of an
[MFEMGlobalScalarVariable.md].

## Overview

The equation a kernel contributes to is labeled according to the test variable name returned from
`getTestVariableName()`, similar to [MFEMKernel.md] for field variables. Derived classes should
override one or both of

- `getBilinearCoefficient()`, to add the product of a coefficient and the trial variable to the left
  hand side of the equation. The trial variable is the global scalar variable returned from
  `getTrialVariableName()`, which is the test variable unless overridden;
- `getLinearCoefficient()`, to add a coefficient to the right hand side of the equation.

Global scalar variables are not associated with a mesh, so the coefficients are evaluated at the
origin. Derived classes should obtain them using `getMeshIndependentCoefficient()`, which reports an
error for coefficients that can only be evaluated in a mesh element.

The available global scalar kernels are [MFEMGlobalScalarMassKernel.md],
[MFEMGlobalScalarTimeDerivativeMassKernel.md] and [MFEMGlobalScalarSourceKernel.md]. Terms coupling
global scalar variables to field variables are added by [MFEMGlobalScalarCouplingKernel.md] and
[MFEMGlobalScalarCouplingBC.md] instead.

!if-end!

!else
!include mfem/mfem_warning.md
