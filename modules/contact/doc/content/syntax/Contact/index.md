# Contact

## Description

The `Contact` block can be used to specify parameters related to mechanical contact enforcement in
MOOSE simulations. The [ContactAction](/actions/ContactAction.md) is associated with this
input block, and is the class that performs the associated model setup tasks. Use of the ContactAction
is not strictly required, but it greatly simplifies the setup of a simulation using contact enforcement.
A high-level description of the contact problem is provided [here](modules/contact/index.md).

This block can be used to specify mechanical normal and tangential contact using several possible
models for the physical behavior of the interaction:

- frictionless
- glued
- coulomb (frictional)

Two parameters select the contact method. `discretization` sets where the contact constraint is
evaluated: at the secondary nodes (`node_to_segment`, the default) or as integrals over a mortar
segment mesh (`mortar`). `enforcement` sets how the constraint is enforced.
[contact_action_supported_table] lists the supported combinations. If
`enforcement` is not given, the default for the chosen discretization is used.

!table id=contact_action_supported_table caption=Supported `discretization` and `enforcement` combinations
| `discretization` | `enforcement` |
|--------------------|--------------------|
| `node_to_segment` | `kinematic` (default), `penalty`, `augmented_lagrange`, `ranfs` (reduced active nonlinear function set) |
| `mortar` | `lagrange_multiplier` (default), `penalty`, `augmented_lagrange` |

For the `coulomb` model, `tangential_enforcement` sets how the tangential constraint is enforced.
It defaults to `enforcement`.
`node_to_segment` with `kinematic` enforcement also supports `tangential_enforcement = penalty`.

Augmented Lagrange enforcement requires an [AugmentedLagrangianContactProblem.md]. Penalty
enforcement of mortar contact cannot be used with that problem.

Mortar contact with `penalty` or `augmented_lagrange` enforcement is a penalty regularization of
the mortar method [!citep](yang2005two).
The contact pressure at each secondary node follows from its weighted gap,
so no Lagrange multiplier unknowns are added.

The `formulation` parameter is deprecated. [contact_action_formulation_table] gives the replacement
for each of its values.

!table id=contact_action_formulation_table caption=Replacement of the deprecated `formulation` parameter
| `formulation` | `discretization` | `enforcement` |
|--------------------|--------------------|--------------------|
| `kinematic` | `node_to_segment` | `kinematic` |
| `penalty` | `node_to_segment` | `penalty` |
| `augmented_lagrange` | `node_to_segment` | `augmented_lagrange` |
| `ranfs` | `node_to_segment` | `ranfs` |
| `mortar` | `mortar` | `lagrange_multiplier` |
| `mortar_penalty` | `mortar` | `penalty`, or `augmented_lagrange` with an [AugmentedLagrangianContactProblem.md] |
| `tangential_penalty` | `node_to_segment` | `kinematic`, with `tangential_enforcement = penalty` |

For 3D mortar contact, the triangulation of clipped overlap polygons can be selected with the
`triangulation` parameter. The `triangulate_triangles` parameter controls whether polygons that
are already triangles are left intact or centroid-subdivided again.

On HEX20 and TET10 meshes, dual mortar contact with a SECOND order Lagrange multiplier uses the
transformed dual basis of [!cite](popp2012dual) (see
[Transformed_dual_basis_for_higher_order_mortar.md]).

## Constructed Objects

The primary task performed by this action is creating the Constraint classes that perform the contact enforcement.
The type of Constraint class(es) constructed depend on the contact method and physical interaction model specified
using the `discretization`, `enforcement` and `model` parameters. [contact_action_constraint_table] shows the Constraint classes
that can be created for various types of contact enforcement.

!table id=contact_action_constraint_table caption=Constraint objects constructed by ContactAction
| Discretization     | Enforcement        | Model   |  Constraint Object   |
|--------------------|--------------------|--------------------|--------------------|
| node_to_segment    | kinematic          | all          | [MechanicalContactConstraint](/constraints/MechanicalContactConstraint.md) |
| node_to_segment    | penalty            | all          | [MechanicalContactConstraint](/constraints/MechanicalContactConstraint.md) |
| node_to_segment    | augmented_lagrange | all          | [MechanicalContactConstraint](/constraints/MechanicalContactConstraint.md) |
| node_to_segment    | ranfs              | frictionless | [RANFSNormalMechanicalContact](/constraints/RANFSNormalMechanicalContact.md) |
| node_to_segment    | kinematic, with `tangential_enforcement = penalty` | coulomb | [MechanicalContactConstraint](/constraints/MechanicalContactConstraint.md) |
| mortar             | lagrange_multiplier | all          | [NormalMortarMechanicalContact](/constraints/NormalMortarMechanicalContact.md) [ComputeWeightedGapLMMechanicalContact.md] |
| mortar             | lagrange_multiplier | coulomb      | [TangentialMortarMechanicalContact](/constraints/TangentialMortarMechanicalContact.md) [ComputeFrictionalForceLMMechanicalContact.md] |
| mortar             | penalty, augmented_lagrange | frictionless | [NormalMortarMechanicalContact](/constraints/NormalMortarMechanicalContact.md) [PenaltyWeightedGapUserObject.md] |
| mortar             | penalty, augmented_lagrange | coulomb | [NormalMortarMechanicalContact](/constraints/NormalMortarMechanicalContact.md) [TangentialMortarMechanicalContact](/constraints/TangentialMortarMechanicalContact.md) [PenaltyFrictionUserObject.md] |

In addition to the Constraint class, several other objects are created, as shown in

!table id=contact_action_otherobj_table caption=Other objects constructed by ContactAction
| Constructed Object | Purpose |
|--------------------|--------------------|
| [ContactPressureAux](/auxkernels/ContactPressureAux.md) | Compute contact pressure and store in an AuxVariable |
| [Penetration](/auxkernels/PenetrationAux.md) | Compute contact penetration and store in an AuxVariable |
| [NodalArea](/userobjects/NodalArea.md) | Compute nodal area and store in an AuxVariable |

## Notes on Node/Face Contact Enforcement

The node/face contact enforcement is based on a primary/secondary algorithm, in
which contact is enforced at the nodes on the secondary surface, which cannot
penetrate faces on the primary surface. As with all such approaches, for the
best results, the primary surface should be the coarser of the two surfaces.

The contact enforcement system relies on MOOSE's geometric search system to
provide the candidate set of faces that can interact with a secondary node at a
given time. The set of candidate faces is controlled by the `patch_size`
parameter and the `patch_update_strategy` options in the
[Mesh](/mesh/MooseMesh.md) block. The patch size must be large enough to
accommodate the sliding that occurs during a time step. It is generally
recommended that the `patch_update_strategy=auto` be used.

The `enforcement` parameter specifies the technique used to enforce contact. The
default option uses a kinematic enforcement algorithm that transfers the
internal forces at secondary nodes to the corresponding primary face, and forces the
secondary node to be at a specific location on the primary face using a penalty
parameter. The converged solution with this approach results no penetration
between the surfaces. The PENALTY algorithm employs a penalty approach, where
the penetration between the surfaces is penalized, and the converged solution
has a small penetration, which is inversely proportional to the penalty
parameter.

Regardless of the formulation used, the robustness of the mechanical contact
algorithm is affected by the penalty parameter. If the parameter is too small,
there will be excessive penetrations with the penalty formulation, and
convergence will suffer with the kinematic formulation. If the parameter is too
large, the solver may struggle due to poor conditioning.

## `System` Parameter

The `system` parameter is deprecated and currently defaults to `Constraint`.

## Gap offset parameters

Gap offset can be provided to the current contact formulation enforced using the [MechanicalContactConstraint](/constraints/MechanicalContactConstraint.md). It can be either `secondary_gap_offset` (gap offset from secondary side) or `mapped_primary_gap_offset` (gap offset from primary side but mapped to secondary side). Use of these gap offset parameters treats the surfaces as if they were virtually extended (positive offset value) or narrowed (negative offset value) by the specified amount, so that the surfaces are treated as if they are closer or further away than they actually are. There is no deformation within the material in this gap offset region.

## Multiple contact pairs

Users may need to set up mechanical contact between multiple contact pairs. For that application, users can provide arrays of primary and secondary boundary names which will match consecutively to define mechanical contact pairs. The same contact-related input parameters will be applied to all contact pairs defined in the action input.

!alert note
The multiple contact pairs feature is not yet available for mortar contact.

!listing test/tests/multiple_contact_pairs/multiple_pairs.i block=Contact

## Rigid surface meshes

The primary side of a contact pair may be a rigid surface mesh: a block of surface elements (for
example `EDGE2` or `EDGE3` elements in 2D, or `QUAD4`, `QUAD9` or `TRI3` elements in 3D) that is
not attached to any volume element. The primary boundary is a nodeset on all of the surface nodes,
which can be generated with [ParsedGenerateNodeset.md] using `included_subdomains`. The
displacement variables must be defined on the surface block, and Dirichlet boundary conditions on
every displacement component prescribe the surface motion. Since the surface has no kernels or
materials, the [!param](/Problem/FEProblem/kernel_coverage_check) and
[!param](/Problem/FEProblem/material_coverage_check) must be disabled.

For mortar formulations, the surface block is given in
[!param](/Contact/ContactAction/primary_surface_blocks), so that no lower-dimensional primary block
is generated. [!param](/Contact/ContactAction/use_petrov_galerkin) is supported and tests the
weighted gap with the standard basis instead of the dual basis. For each displacement component that
is prescribed by a nodal boundary condition on the surface, the contact Jacobian rows of the surface
are not computed, since that condition replaces them [!cite](carvalho2023efficient). Node/face
formulations use surface elements whose nodes are all in the primary nodeset as contact faces
without additional input. Their contact normal follows the right-hand rule from the surface element
node ordering and must point toward the secondary body; otherwise no contact is detected.
[OrientSurfaceMeshGenerator.md] can orient `TRI` and `QUAD` surfaces.

!listing test/tests/rigid_surface/rigid_surface_3d.i block=Mesh Contact

## Explicit dynamics

For explicit dynamics contact setup, the action [ExplicitDynamicsContactAction](/actions/ExplicitDynamicsContactAction.md) is to be used.

## Example Input syntax id=example

Node/face frictionless contact:

!listing test/tests/sliding_block/sliding/frictionless_kinematic.i block=Contact

Node/face frictional contact:

!listing test/tests/sliding_block/sliding/frictional_02_penalty.i block=Contact

Normal (frictionless) mortar contact:

!listing test/tests/bouncing-block-contact/ping-ponging/mortar-no-ping-pong_weighted.i block=Contact

Normal and tangential (frictional) mortar contact:

!listing test/tests/3d-mortar-contact/frictional-mortar-3d-action.i block=Contact

Gap offset:

!listing test/tests/mechanical_constraint/frictionless_kinematic_gap_offsets.i block=Contact

!syntax parameters /Contact/ContactAction

!syntax inputs /Contact/ContactAction

!syntax children /Contact/ContactAction

!bibtex bibliography
