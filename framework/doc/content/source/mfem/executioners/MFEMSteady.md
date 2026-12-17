# MFEMSteady

!if! function=hasCapability('mfem')

## Overview

`MFEMSteady` is the `Executioner` class used to solve time independent MFEM finite element problems,
calling the [MFEMProblemSolve.md] solve object to execute one or more MFEM `ProblemOperators`.

As in all `Executioner` classes using the [MFEMProblemSolve.md] solve object, the desired device and assembly
level to use during problem set-up and solution can be selected.

## MultiApp Fixed Point Iterations

`MFEMSteady` supports [MultiApp fixed point iterations](FixedPointAlgorithms/index.md) with the
Picard algorithm only. Relaxation, and the transformation of variables or postprocessors, are not
supported, whether requested in this application or by a parent application for an MFEM
sub-application. By default, the iterations converge on the residual norm of the MFEM problem,
assembled with the latest transferred data. Eigenproblems cannot evaluate this norm, so for them set
`disable_fixed_point_residual_norm_check = true` and use another convergence criterion, such as
`custom_pp`.

## Example Input File Syntax

!listing test/tests/mfem/kernels/diffusion.i block=Executioner

!syntax parameters /Executioner/MFEMSteady

!syntax inputs /Executioner/MFEMSteady

!syntax children /Executioner/MFEMSteady

!if-end!

!else
!include mfem/mfem_warning.md
