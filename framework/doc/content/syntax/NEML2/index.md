# NEML2 syntax

!if! function=hasCapability('neml2')

The `[NEML2]` block in the MOOSE input file is the entry point for defining NEML2 material model(s). All parameters are listed at [the bottom of the page](syntax/NEML2/index.md#syntax-list).

!alert note
This page is +user-facing+, i.e., the [Input file syntax](syntax/NEML2/index.md#input-syntax) section explains how to write the MOOSE input file in order to connect MOOSE to NEML2 for material modeling. +For developers+, please refer to the [NEML2Action](NEML2Action.md) and [NEML2ActionCommon](NEML2ActionCommon.md) pages regarding what objects are constructed by the underlying Action.

## Evaluation domains id=domains

A NEML2 model is evaluated at quadrature points. Each sub-block chooses which quadrature points to
use with three independent parameters:

| Parameter                  | Quadrature points that are evaluated                                                                                                                                    | Default |
| :------------------------- | :---------------------------------------------------------------------------------------------------------------------------------------------------------------------- | :------ |
| [!param](/NEML2/volume)    | Element interiors                                                                                                                                        | `true`  |
| [!param](/NEML2/boundary)  | The owner side of each entry in the listed sidesets. The owner element must lie in the NEML2 domain.                                                     | empty   |
| [!param](/NEML2/interface) | +Both+ sides of each entry in the listed internal sidesets. The owner and neighbor elements must both lie in the NEML2 domain.                           | empty   |

!alert note title=`block` and `volume` have different roles
[!param](/NEML2/block) is a list that defines which mesh subdomains belong to the NEML2 domain.
[!param](/NEML2/volume) is a boolean; it does not name or select blocks. It only determines whether
the element-interior quadrature points of the selected blocks are included in the evaluation domain.
The `boundary` and `interface` parameters independently add side quadrature points.

At least one domain must be selected, which gives seven supported cases (V = volume, B = boundary,
I = interface):

| Case      | Settings                                                    |
| :-------- | :---------------------------------------------------------- |
| V         | `volume = true` (default)                                   |
| B         | `volume = false`, `boundary = '...'`                        |
| I         | `volume = false`, `interface = '...'`                       |
| V + B     | `volume = true`, `boundary = '...'`                         |
| V + I     | `volume = true`, `interface = '...'`                        |
| B + I     | `volume = false`, `boundary = '...'`, `interface = '...'`   |
| V + B + I | `volume = true`, `boundary = '...'`, `interface = '...'`    |

### Example

The sub-block below evaluates the model `sum = A + B` in all three domains, with `A = x` taken from a
variable and `B = y + t` taken from a material property:

!listing test/tests/neml2/evaluation_domains/evaluation_domains.i block=NEML2

After the first time step ($t = 1$), the average of `sum` is 2.0 over the volume, 1.5 on the `left`
boundary ($x = 0$), and 2.0 on the interface at $x = 0.5$. Each value is computed from inputs at that
domain's own quadrature points. Side values are not copied from the volume.

### Choosing the domains

Select a domain for every place where a NEML2 output is used:

| Object that uses the NEML2 output                                                  | Required setting             |
| :--------------------------------------------------------------------------------- | :--------------------------- |
| Kernels, block materials, element postprocessors                                   | `volume = true`              |
| Boundary conditions or side postprocessors on sideset `S` on the edge of the NEML2 domain | `S` is listed in `boundary`  |
| Interface kernels or interface postprocessors on internal sideset `S`              | `S` is listed in `interface` |

An output exists only where it was evaluated. Using it anywhere else is an error. For example, a
side postprocessor on `left` fails if `volume = true` but `left` is not listed in `boundary`. MOOSE
does not reuse volume values on a side, because volume and side quadrature points are at different
locations.

The NEML2 domain is the set of blocks in [!param](/NEML2/block), or all mesh blocks when
[!param](/NEML2/block) is empty. MOOSE evaluates a boundary on the element that owns each side (see
[DomainUserObject side execution](syntax/UserObjects/index.md#domain-user-object-side-execution)).
Each side of a selected sideset is one of the four cases illustrated below. The dots mark the
quadrature-point evaluations created for each assignment.

!media media/neml2/neml2_sidesets.svg
       id=fig:neml2-sidesets
       caption=NEML2 side evaluation relative to the NEML2 domain. Explicitly assigning an internal sideset to `boundary` evaluates only its owner side, while assigning it to `interface` creates one batch span for each element side.

| Side of the sideset                                                      | `boundary`              | `interface`           |
| :----------------------------------------------------------------------- | :---------------------- | :-------------------- |
| 1. Owner in the NEML2 domain, no other element (external boundary)       | Owner side evaluated    | Rejected              |
| 2. Owner in the NEML2 domain, other element outside it                   | Owner side evaluated    | Rejected              |
| 3. Owner and other element both in the NEML2 domain                      | Owner side evaluated    | Both sides evaluated  |
| 4. Owner outside the NEML2 domain, other element inside it (reversed)    | Rejected                | Rejected              |

Every side of a sideset listed in [!param](/NEML2/interface) must be case 3. The same sideset cannot
be listed in both [!param](/NEML2/boundary) and [!param](/NEML2/interface).

Case 3 in [!param](/NEML2/boundary) is a special use. Only the owning element's side is evaluated, so
NEML2 outputs do not exist on the other side and cannot be used there, for example as the neighbor
value of an interface kernel. List the sideset in [!param](/NEML2/interface) to evaluate both sides.

### Boundary of a block-restricted domain id=block-restricted-boundary

When a `[NEML2]` sub-block is restricted to a subset of subdomains via [!param](/NEML2/block), an
internal sideset along the edge between the NEML2 block and a neighboring block outside
[!param](/NEML2/block) bounds the NEML2 domain (case 2). List such a sideset in
[!param](/NEML2/boundary), not [!param](/NEML2/interface): only the side inside the NEML2 domain has
the NEML2 model and is evaluated.

A `boundary` sideset can also extend beyond the NEML2 domain. In [fig:neml2-partial-sideset], the
sideset `bottom` spans the NEML2 block `A` and the block `B` outside it. Its sides on `A` are case 1
and are evaluated. Its sides on `B` touch no element of the domain, so no NEML2 output is computed
there, and `NEML2Action` prints an informational message that names the sideset. Objects on such a
sideset must not use NEML2 outputs on the sides outside the domain. A `boundary` sideset with no side
owned by an element in the NEML2 domain is an input error.

!media media/neml2/neml2_partial_sideset.svg
       id=fig:neml2-partial-sideset
       caption=A `boundary` sideset that extends beyond the NEML2 domain. Only the sides of `bottom` owned by the NEML2 block `A` are evaluated.

Sideset orientation matters because a sideset entry is attached to one element and one of its sides;
that element is the owner. NEML2 `boundary` evaluation runs only on this owner side. If the owner is
outside the NEML2 domain and its neighbor is inside (case 4), the action cannot evaluate the requested
NEML2 boundary data and reports an input error rather than silently skipping the side.

Use [FlipSidesetGenerator.md] when an existing internal sideset has this reversed ownership. It moves
each sideset entry from its current owner to the neighboring element's corresponding side. It does
not move the geometric face, create a different interface, or change the sideset name; it only makes
the element on the other side the owner. For example, the following generator chain first creates
`left_block_right_block` with `right_block` as its owner and then flips it so that `left_block`, the
NEML2 block, owns the sideset:

```
[Mesh]
  [interface]
    type = SideSetsBetweenSubdomainsGenerator
    input = right_block
    new_boundary = left_block_right_block
    primary_block = right_block
    paired_block = left_block
  []
  [flip_interface]
    type = FlipSidesetGenerator
    input = interface
    boundary = left_block_right_block
  []
[]
```

`FlipSidesetGenerator` is preferred over reconstructing the sideset because it operates directly on
an existing sideset and changes only its ownership. It therefore also applies when the sideset has a
more complicated origin or geometry than a single interface between two blocks.

The input below restricts the NEML2 model to `left_block` and evaluates it in the volume of
`left_block`, on the external boundary `left`, and on the `left_block` side of
`left_block_right_block`:

!listing test/tests/neml2/evaluation_domains/block_restricted_boundary.i block=Mesh NEML2

### Selection keywords id=selection-keywords

Each keyword is accepted only in the parameter listed below; sideset cases are those of the table
above.

| Keyword                           | Parameter                  | Selects                                                                  |
| :-------------------------------- | :------------------------- | :----------------------------------------------------------------------- |
| `ANY_BLOCK_ID`                    | [!param](/NEML2/block)     | Every block of the mesh, as when [!param](/NEML2/block) is empty         |
| `ANY_DOMAIN_BOUNDARY_ID`          | [!param](/NEML2/boundary)  | Every sideset whose sides touching the NEML2 domain are all case 1 or 2  |
| `ANY_DOMAIN_INTERNAL_BOUNDARY_ID` | [!param](/NEML2/interface) | Every sideset whose sides are all case 3                                 |
| `ANY_BOUNDARY_ID`                 | None                       | Rejected, because it would suggest every sideset of the mesh             |

The sideset keywords are relative to the NEML2 domain, not the mesh. With [!param](/NEML2/block) set
to `A`, `ANY_DOMAIN_BOUNDARY_ID` selects the external sidesets of `A` and a sideset between `A` and
another block `B` owned by `A`. That sideset is internal to the mesh but bounds the NEML2 domain, so
`ANY_DOMAIN_INTERNAL_BOUNDARY_ID` does not select it. The keywords may be combined with sideset names;
a named sideset keeps the parameter it is listed under. Sidesets that do not touch the NEML2 domain
are ignored, and the two sideset keywords never select the same sideset.
Selection is per sideset: a side between `A` and `B` that belongs to no sideset is never selected,
so create one with [SideSetsBetweenSubdomainsGenerator.md] as shown above.

`NEML2Action` reports an error when a keyword matches no sideset, or when a sideset touching the NEML2
domain cannot be classified for the keyword:

- for `ANY_DOMAIN_BOUNDARY_ID`, a sideset with a case 4 side, or with case 1 or 2 sides mixed with
  case 3 sides (list it by name in [!param](/NEML2/boundary) to evaluate every side on its owner);
- for `ANY_DOMAIN_INTERNAL_BOUNDARY_ID`, a sideset with case 3 sides mixed with case 1, 2, or 4 sides.

!listing test/tests/neml2/evaluation_domains/sideset_keywords.i block=NEML2

### Where the inputs come from

In every domain, NEML2 inputs are read at that domain's quadrature points:

- +Variables and functions+ are evaluated at each selected quadrature point. On a selected side, the
  gatherer evaluates them at the side quadrature points. For a variable, this means interpolating its
  finite element solution from the owning element or neighboring element, as appropriate; there is no
  separately stored variable "side value," and the variable does not need to be boundary- or
  interface-specific.
- +Material properties from ordinary block materials+ are read from the volume material data in
  element interiors, from the face material data on selected boundaries and on the current side of an
  interface, and from the neighbor material data on the other side of an interface. Each material
  input must therefore be available in every selected domain.
- +Material properties from an `InterfaceMaterial`+ are stored separately by MOOSE and must be listed
  in [!param](/NEML2/interface_material_inputs). Such properties exist only on internal interfaces,
  so this option requires `volume = false` and an empty `boundary`. An interface material property is
  an interface-level quantity: the same value is supplied to the batch entries for the owner and
  neighbor sides. Ordinary block-material and variable inputs may instead have different values on
  those two sides.

!alert note title=Evaluation domain and material source are independent
The [!param](/NEML2/interface) parameter selects two-sided evaluation locations. It does not by itself
indicate that an input comes from a MOOSE `InterfaceMaterial`; list each such MATERIAL input in
[!param](/NEML2/interface_material_inputs). Conversely, explicitly assigning an internal sideset to
[!param](/NEML2/boundary) supports owner-side evaluation of ordinary side data, but not an input from
an `InterfaceMaterial`.

### Stateful interface models

A stateful boundary or interface model can set [!param](/NEML2/manage_state_advance) to `true` so that
NEML2 retains and advances its state using the side batch layout. This is required when a
boundary-restricted NEML2 output is fed back to the model as an old input, because that state cannot
currently be advanced through the ordinary stateful MOOSE material path on interface sides. The NEML2
traction-separation-law test demonstrates this pattern:

!listing modules/solid_mechanics/test/tests/neml2/traction_separation_law/bilinear_mixed_neml2.i
         block=NEML2
         caption=An interface material supplies the displacement jump to a stateful NEML2 cohesive model evaluated on both sides of the interface.

## Input File Syntax id=input-syntax

The basic structure of the `[NEML2]` block is shown below.

!listing test/tests/neml2/custom_model.i block=NEML2

The `[NEML2]` block has two parts:

1. A common area directly underneath the `[NEML2]` block.
2. Nested sub-blocks.

In the above example, there is only one sub-block named `[all]`. However, there can be as many sub-blocks as appropriate. Most of the parameters specified in the common area are also applied to each sub-block. In the case where a parameter is defined both in the common area and under a sub-block, the parameter defined under the sub-block takes precedence.

Sub-blocks are used to specify multiple NEML2 material models used in the same simulation. The following example demonstrates the use of sub-blocks to specify two NEML2 material models on two different subdomains.

!listing test/tests/neml2/blocks_different_model.i block=NEML2

In each sub-block, there are a total of 6 groups of parameters that can be specified:

1. Configuration of the model
2. Transfer of input variables
3. Transfer of model parameters
4. Transfer of output variables
5. Transfer of derivatives (of output variables w.r.t. input variables)
6. Transfer of derivatives (of output variables w.r.t. model parameters)

The configuration of model is controlled by parameters such as [!param](/NEML2/model), [!param](/NEML2/device), etc., each of which is explained in the syntax documentation at the bottom of the page.

NEML2 models run through one of two runtimes, selected by [!param](/NEML2/eager). By default (`eager = false`) the *cpp-aoti* runtime evaluates an ahead-of-time-compiled artifact produced by `neml2-compile`, with no Python interpreter at runtime; here [!param](/NEML2/input) is the artifact folder that `neml2-compile` writes (the `metadata.json` inside it, or the legacy `<model>_aoti.i` stub, are also accepted). Setting `eager = true` selects the *cpp-eager* runtime, which embeds a Python interpreter and loads the model directly from the source NEML2 input file given by [!param](/NEML2/input). The cpp-eager runtime is required for NEML2 models hosted inside a MOOSE application as Python modules, which are imported via [!param](/NEML2/load) (only valid with `eager = true`).

[!param](/NEML2/input_types) is a list of enums denoting the type of the MOOSE data structure used to hold the input variables. The following enums are supported

- `TIME`: Simulation time.
- `SCALAR`: The input variables are retrieved from a scalar variable and broadcast to all quadrature points.
- `FUNCTION`: The input variables are retrieved from a function evaluated at each quadrature points.
- `VARIABLE`: The input variables are retrieved from (auxiliary) variables interpolated at each quadrature point.
- `MATERIAL`: The input variables are retrieved from material properties stored at each quadrature point.

All NEML2 input variables are automatically retrieved from the host MOOSE simulation. Quantities with the same name as each input variable are retrieved. An error is raised if ambiguity exists, in which case [!param](/NEML2/input_types) and [!param](/NEML2/inputs) can be used to explicitly specify the type of quantities to be retrieved.

All NEML2 output variables are retrieved and stored as MOOSE material properties after each evaluation, unless [!param](/NEML2/auto_output) is set to `false`.

For stateful variables, i.e., input variables needing values from previous time steps (usually with suffix `~N` with `N` being the number of steps backward in time), the corresponding MOOSE quantities from previous time steps are automatically retrieved. The advance of stateful variables is managed by the MOOSE native material system, unless [!param](/NEML2/manage_state_advance) is set to true, in which case NEML2 handles the storage and advance of stateful variables. Note that currently `manage_state_advance = true` is not compatible with mesh change events.

It is worth noting that for [!param](/NEML2/derivatives) and [!param](/NEML2/parameter_derivatives), a pair of names must be specified for each entry. The first name in the pair denotes the quantity (NEML2 output variable) to take derivative of, and the second name in the pair denotes the quantity (NEML2 input variable or model parameter) to take derivative with respect to. Pairs are delimited by `;`.

## Inspect NEML2 information

The command-line option `--parse-neml2-only` can be used to inspect the NEML2 material model *without* running the entire simulation, i.e.

```bash
my-app-opt -i input.i --parse-neml2-only
```

## Work scheduling and dispatching

NEML2 evaluation maps naturally onto MOOSE's MPI domain decomposition: each MPI rank evaluates the batch of quadrature points it owns. With the cpp-aoti runtime, [!param](/NEML2/device) takes a list of devices and the work is dispatched with NEML2's MPI scheduler, which round-robins the device list over the MPI ranks on each node:

- one device per rank when the rank and device counts match,
- device sharing when there are more ranks than devices,
- an error when there are fewer ranks than devices (idle devices are disallowed).

A single `cpu` entry (the default) sends every rank's local batch to the CPU. To drive several GPUs, list them, e.g. `device = 'cuda:0 cuda:1 cuda:2 cuda:3'`. [!param](/NEML2/device_batch) optionally sets a per-device chunk size along the leading batch axis (`0`, the default, runs the whole local batch at once); it must have length 1 (broadcast to all devices) or the same length as [!param](/NEML2/device).

The cpp-eager runtime does not dispatch; it pins the model to the first entry of [!param](/NEML2/device).

!alert tip
For more information on NEML2's schedulers and dispatchers, please refer to the [NEML2 documentation](https://applied-material-modeling.github.io/neml2/system-schedulers.html).

!syntax parameters /NEML2/NEML2ActionCommon id=syntax-list
                                            heading=Common parameters
                                            heading-level=2

!syntax parameters /NEML2/NEML2Action id=syntax-list
                                            heading=Sub-block parameters
                                            heading-level=2

!if-end!

!else

!include neml2/neml2_warning.md
