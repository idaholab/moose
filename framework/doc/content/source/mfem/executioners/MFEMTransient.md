# MFEMTransient

!if! function=hasCapability('mfem')

## Overview

`MFEMTransient` is the `Executioner` class used to solve time dependent MFEM finite element
problems, calling the [MFEMProblemSolve.md] solve object to execute one or more
MFEM `TimeDependentProblemOperators`.

As in all `Executioner` classes using the [MFEMProblemSolve.md] solve object,
the desired device and assembly level to use during problem set-up and solution can be selected.

Currently, only simulations with an implicit backwards Euler time integrator are supported.
However, the [TimeStepper](/TimeSteppers/index.md) system is fully supported providing wide choice for the timestep(s) `dt`.

## MultiApp Fixed Point Iterations

`MFEMTransient` supports [MultiApp fixed point iterations](FixedPointAlgorithms/index.md) with the
Picard algorithm only. Relaxation, and the transformation of variables or postprocessors, are not
supported, whether requested in this application or by a parent application for an MFEM
sub-application. Every iteration solves the time step again from the solution at its start, so
iterating does not advance the solution further in time. By default, the iterations converge on the
residual norm of the MFEM problem, assembled for the current time step with the latest transferred
data.

## Example Input File Syntax

!listing test/tests/mfem/kernels/heattransfer.i block=Executioner

!syntax parameters /Executioner/MFEMTransient

!syntax inputs /Executioner/MFEMTransient

!syntax children /Executioner/MFEMTransient

!if-end!

!else
!include mfem/mfem_warning.md
