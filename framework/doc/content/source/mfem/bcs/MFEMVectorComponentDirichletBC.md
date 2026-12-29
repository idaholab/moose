# MFEMVectorComponentDirichletBC

!if! function=hasCapability('mfem')

## Overview

Boundary condition for enforcing an essential (Dirichlet) boundary condition on a single component
of a vector $H^1$ conforming variable on the boundary, leaving the other components unconstrained.
The boundary value is a scalar coefficient that may vary in space and/or time.

## Example Input File Syntax

!listing test/tests/mfem/bcs/vector_component_dirichlet.i block=BCs

!syntax parameters /BCs/MFEMVectorComponentDirichletBC

!syntax inputs /BCs/MFEMVectorComponentDirichletBC

!syntax children /BCs/MFEMVectorComponentDirichletBC

!if-end!

!else
!include mfem/mfem_warning.md
