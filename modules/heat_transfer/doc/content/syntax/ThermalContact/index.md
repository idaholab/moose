# Thermal Contact

This syntax is used to model thermal contact between surfaces using a node-on-face approach.

### Gap offset parameters

Gap offset can be provided to the current contact formulation via the `PenetrationAux`. It can be either `secondary_gap_offset` (gap offset from secondary side) or `mapped_primary_gap_offset` (gap offset from primary side but mapped to secondary side). Use of these gap offset parameters treats the surfaces as if they were virtually extended (positive offset value) or narrowed (negative offset value) by the specified amount, so that the surfaces are treated as if they are closer or further away than they actually are. There is no  resistance to heat transfer within the material in this gap offset region.

### Postprocessing the gap heat flux

The heat flux crossing the interface can be computed from the one-sided temperature gradient with
[SideDiffusiveFluxIntegral.md], but that would incur the discretization error of the gradient
computation and does not match the heat flux across the two surfaces. To obtain the flux the gap model
actually imposed, set `extra_vector_tags` on the action. The tag is forwarded to the objects the
action creates, so their residual contributions accumulate in the named vector, which must also be
declared in [`extra_tag_vectors`](syntax/Problem/index.md). A [TagVectorAux.md] can be used to set a nodal auxiliary variable with that vector, and summing it over each of the two surfaces with
[NodalSum.md] gives the flux applied on each side.

This works for both thermal contact methods here. With `quadrature = true` the tag reaches the gap heat
transfer boundary conditions built on each surface. With `quadrature = false` the primary surface
carries no boundary condition, the heat is applied only through point sources,
which similarly contribute to the tagged vector.

!alert warning title=Differences in flux measure the conservation error
With `quadrature = true` the action builds an independent boundary condition on each surface, and
each one integrates the gap flux over its own faces using its own projection of the opposite side.
Those two integrals cancel only when both are evaluated exactly, and the difference between them is
energy the interface creates or destroys.

This error notably occurs if the interface is non-planar, +and+ the two
surfaces are meshed differently. In the test referenced below that configuration produces a 0.25% surplus, confirmed independently by tagging the boundary condition that removes heat from the model.

The `quadrature = false` path does not have this problem, because its point sources deliver the flux
the secondary-side boundary condition computed instead of forming a second independent integral.

!listing test/tests/gap_heat_transfer_flux_tag/gap_flux_conservation.i block=ThermalContact Problem AuxVariables AuxKernels

### Multiple contact pairs (node/face)

Users may need to set up thermal contact between multiple contact pairs. For that application, users can provide arrays of primary and secondary boundary names which will match consecutively to define thermal contact pairs. The same thermal contact-related input parameters will be applied to all contact pairs defined in the action input.

!listing test/tests/multiple_contact_pairs/multiple_contact_pairs.i block=ThermalContact
