# MFEMRefinementMarker

!if! function=hasCapability('mfem')

## Summary

Wrapper around `mfem::ThresholdRefiner`. Input file needs to have the name of an estimator to construct correctly.

## Overview

Currently contains one method for h-refinement (`hRefine`)  and another for p-refinement (`pRefine`).
Both advance an internal counter which determines how many refinement steps have been taken.
In a transient run the counters are not reset between time steps, so `max_h_level` and
`max_p_level` limit the refinement over the whole run. As elements are never coarsened, this bounds
the size of the mesh. A later time step is therefore refined only if earlier steps did not reach
these limits, e.g. because their error estimate was zero.

## Example Input File Syntax

!listing mfem/kernels/diffusion_amr.i block=Adaptivity

!syntax parameters /Adaptivity/Markers/MFEMRefinementMarker

!syntax inputs /Adaptivity/Markers/MFEMRefinementMarker

!syntax children /Adaptivity/Markers/MFEMRefinementMarker
!if-end!

!else
!include mfem/mfem_warning.md
