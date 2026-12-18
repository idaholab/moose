# Rank Two Scalar Aux

!syntax description /AuxKernels/RankTwoScalarAux

## Description

This AuxKernel uses a set of functions to compute scalar quantities such as
invariants and components in specified directions from rank-2 tensors such as
stress or strain.  See [RankTwoScalarTools](RankTwoScalarTools.md) for further
information.

### Example Input File Syntax

!listing modules/solid_mechanics/test/tests/material_limit_time_step/elas_plas/nafems_nl1_lim.i
         block=AuxKernels/vonmises

An AuxVariable is required to store the AuxKernel information. Note that the name of the AuxVariable
is used as the argument for the `variable` input parameter in the `RankTwoScalarAux` block.

!listing modules/solid_mechanics/test/tests/material_limit_time_step/elas_plas/nafems_nl1_lim.i
         block=AuxVariables/vonmises

As with the [RankTwoAux](/RankTwoAux.md) AuxKernel, `RankTwoScalarAux` requires the inclusion of an
AuxVariable block for each AuxKernel block.

## AuxVariable Order

!alert! note title=Elemental vs Nodal Visualization of Quadrature Field Values
Results will have different quality based on the AuxVariable:

- +Elemental Constant Monomial+ Using an AuxVariable with `family = MONOMIAL` and `order = CONSTANT` will give a constant value of
  the AuxVariable for the entire element, which is computed by taking a volume-weighted average of the integration
  point quantities. This is the default option using SolidMechanics Action and requires the least computational cost.
- +Elemental Higher-order Monomial+ Using an AuxVariable with `family = MONOMIAL` and `order = FIRST` or higher will result in
  fields that vary linearly (or with higher order) within each element. Because the Exodus mesh format does not
  support higher-order elemental variables, these AuxVariables are output by libMesh as nodal variables for visualization
  purposes. Using higher order monomial variables in this way can produce smoother visualizations of results for a properly
  converged simulation.
- +Nodal Lagrange+ Using `RankTwoScalarAux` with an AuxVariable with `family = LAGRANGE` is
  deprecated. For a smooth nodal field of a scalar quantity, compute it as a material property with
  [RankTwoInvariant](RankTwoInvariant.md) or a similar material, then recover it with a
  [NodalPatchRecoveryMaterialProperty](NodalPatchRecoveryMaterialProperty.md) UserObject and a
  [NodalPatchRecoveryAux](NodalPatchRecoveryAux.md) AuxKernel. This nodal patch recovery
  supports block restriction and parallel runs. It reads non-AD properties only; convert an AD
  property with [MaterialADConverter](MaterialADConverter.md) first, as in the following input.
!alert-end!

!listing modules/solid_mechanics/test/tests/action/material_output_first_lagrange_manual.i block=Materials/vonmises Materials/vonmises_nonad UserObjects AuxKernels

!syntax parameters /AuxKernels/RankTwoScalarAux

!syntax inputs /AuxKernels/RankTwoScalarAux

!syntax children /AuxKernels/RankTwoScalarAux

!bibtex bibliography
