# NEML2Action

!if! function=hasCapability('neml2')

!syntax description /NEML2/NEML2Action

!alert note
This page is developer-facing. Users please refer to the [NEML2 syntax](syntax/NEML2/index.md) documentation.

## Overview

This is the primary action responsible for constructing objects for transferring data back and forth between MOOSE and NEML2, as well as for executing the NEML2 model.

Four types of objects are constructed by this action:

- +Gatherer+: Object responsible for gathering MOOSE data.
- +Retriever+: Object responsible for retrieving NEML2 data and assigning it back to MOOSE data structures.
- +Index generator+: Object responsible for generating the element-to-batch-index map.
- +Executor+: Object responsible for sending data gathered by gatherers to NEML2, execute the NEML2 model, and have the outputs ready for retrieval by retrievers.

Currently supported objects are summarized below.

| Type            | MOOSE object(s)                                                 |
| :-------------- | :-------------------------------------------------------------- |
| Gatherer        | [MOOSEQuantityToNEML2](MOOSEQuantityToNEML2.md)                 |
| Retriever       | [NEML2ToMOOSEMaterialProperty](NEML2ToMOOSEMaterialProperty.md) |
| Index generator | [NEML2BatchIndexGenerator](NEML2BatchIndexGenerator.md)         |
| Executor        | [NEML2ModelExecutor](NEML2ModelExecutor.md)                     |

Multiple gatherers and retrievers may be created by this action, but each instance of the action creates one and only one index generator and executor.  Each step performed by this action is explained in one of the following sections, in the order of execution.

## Applying common parameters

Recall that input file parameters in the common area under the `[NEML2]` block defined by the [NEML2ActionCommon](NEML2ActionCommon.md) are shared by all sub-blocks. The first step is to retrieve the common parameters and apply them to this sub-block. This happens in the constructor of the action. Note that parameters defined in the sub-block overrides the parameters defined in the common area.

## Creating the NEML2 model

By the time this action "acts", the NEML2 input file must have already been parsed and loaded by [NEML2ActionCommon](NEML2ActionCommon.md). Therefore, the NEML2 model associated with this action can be directly created using the name given by [!param](/NEML2/model).

## NEML2 model introspection

A high-level summary of the NEML2 model is printed to the console, including model name, evaluation device, as well as a table summarizing the model's variables, parameters, and buffers.

NEML2 model allows introspection, i.e., variable and parameter names, tensor types, and storage sizes can be inferred after the model is loaded. Five maps are set up upon introspection of the NEML2 model:

1. A map between MOOSE data structures and NEML2 +input variables+.
2. A map between MOOSE data structures and NEML2 +model parameters+.
3. A map between MOOSE data structures and NEML2 +output variables+.
4. A map between MOOSE data structures and NEML2 output +derivatives+.
5. A map between MOOSE data structures and NEML2 +parameter derivatives+.

These maps are used later to create objects for transferring data between MOOSE and NEML2.

## Creating MOOSEToNEML2 gatherers id=gatherer

This step involves the creation of `MOOSEToNEML2` gatherers for NEML2 input variables and model parameters. The first two maps mentioned in the previous section are used. The maps are looped through to create objects one-by-one.

Note that the correct type of object is selected/created relying on NEML2 model introspection. For example, if a NEML2 input variable is of type `SR2`, we can infer that the corresponding MOOSE data structure should be `SymmetricRankTwoTensor`.

## Creating the NEML2 index generator and model executor

Next, a [NEML2BatchIndexGenerator](NEML2BatchIndexGenerator.md) and a [NEML2ModelExecutor](NEML2ModelExecutor.md) excutor are created. The list of [!param](/UserObjects/NEML2ModelExecutor/gatherers) and [!param](/UserObjects/NEML2ModelExecutor/param_gatherers) are automatically filled out by this action.

## Creating NEML2ToMOOSE retrievers

The last step is creating the `NEML2ToMOOSE` retrievers to retrieve NEML2 model outputs (and their derivatives) back to MOOSE. This step is similar to [creating MOOSEToNEML2 gatherers](NEML2Action.md#gatherer).

## Evaluation-domain implementation id=domain-implementation

See the [user-facing NEML2 syntax](syntax/NEML2/index.md#domains) for selecting evaluation domains and
the rules for valid boundaries and interfaces. This section documents only how `NEML2Action`
implements those selections in the objects it constructs.

The action passes each domain setting to the generated objects as follows:

| NEML2 sub-block setting | Gatherers and index generator | Output retrievers |
| :---------------------- | :---------------------------- | :---------------- |
| `block = <blocks>` | `block = <blocks>` | Restricts the volume retriever when `volume = true` |
| `volume = <bool>` | `volume = <bool>` | Creates a volume retriever when `true` |
| `boundary = <sidesets>` | `boundaries = <sidesets>`; creates one batch span for the owning-element side | The side retriever reads that owning-element span |
| `interface = <sidesets>` | `interface_boundaries = <sidesets>`; creates one batch span for each adjacent element | The side retriever reads the corresponding span in the current and neighbor material contexts |

Before constructing these objects, the action resolves sideset keywords and validates the selection
against the rules in the user-facing documentation. It reduces the sideset classification across MPI
ranks, so the generated gatherers, batch index generator, and retrievers receive only resolved,
explicit sideset lists.

+Batch layout.+ The gatherers and the index generator are domain user objects with the same spatial
restrictions, so they visit the same locations in the same order. Each visited location receives one
contiguous span of the NEML2 batch, with one entry per quadrature point:

- a volume span for each element when `volume = true`,
- a side span for each `(element ID, side)` pair on a selected boundary whose owning element is in
  the NEML2 domain,
- two side spans for each face on a selected interface (where the elements on both sides are in the
  NEML2 domain), one for each of the two elements.

Volume spans are keyed by element ID and side spans by `(element ID, side)`, in separate maps. A
retriever never converts between the two, because volume and side quadrature points do not coincide.

+Retrievers.+ Both retriever types are ordinary [MOOSE `Material` objects](syntax/Materials/index.md),
not separate "block material" or "boundary material" classes:

- With `volume = true`, each output has a `Material` restricted to the subdomains selected by `block`.
  This retriever reads volume spans in element interiors and matching side spans when MOOSE
  [evaluates it on a selected face](syntax/Materials/index.md#evaluation-of-material-properties-on-element-faces).
- When `boundary` or `interface` is nonempty, each output also has a `Material` restricted to the
  sorted, deduplicated union of those sidesets. This retriever reads only matching side spans.

+Safety checks.+ A retriever stops with an error if

- no span exists for the current element or element side, which means the location was not selected;
- the span size differs from the number of quadrature points in the current quadrature rule.

+Interface material inputs.+

+Why a separate setting is needed.+ MOOSE stores material properties in different data stores:

- An ordinary `Material` supplies properties through volume, face, or neighbor material data,
  depending on where it is reinitialized. NEML2 input gatherers use these data stores by default.
- An [MOOSE `InterfaceMaterial`](syntax/Materials/index.md#interface-material-objects) supplies
  properties only through interface material data during internal-interface evaluation.

Consequently, a NEML2 gatherer cannot read an `InterfaceMaterial` property through its default data
path. Listing that property in [!param](/NEML2/interface_material_inputs) makes the action configure
the corresponding gatherer to read from interface material data instead.

+Three separate roles are involved.+

1. A user-defined `InterfaceMaterial` produces a MOOSE material property. It is declared separately
   in `[Materials]`.
2. A generated NEML2 input gatherer reads that property. `interface_material_inputs` selects its data
   store; it does not create a material or select a sideset.
3. A generated NEML2 output retriever writes the model outputs back as MOOSE material properties.
   It does not provide the model inputs.

The following tested input demonstrates the complete data flow:

!listing test/tests/neml2/interface_materials/linear_cohesive_interface.i
         start=[Materials]
         end=[InterfaceKernels]
         include-end=false
         id=interface-material-input-example
         caption=Using a property from a MOOSE `InterfaceMaterial` as a NEML2 input.

+Reading the example.+

1. `JumpInterfaceMaterial` produces the MOOSE property `jump` on the `A_B` sideset.
2. `inputs = 'jump'` maps this MOOSE property to a NEML2 model input.
3. `interface_material_inputs = 'jump'` makes the generated gatherer read `jump` from interface
   material data.
4. `interface = 'A_B'` selects where all model inputs are gathered and the NEML2 model is evaluated.
5. After the evaluation, a generated output retriever writes the NEML2 output `q` back as a MOOSE
   material property. `SimpleCohesiveFlux` then consumes `q`.

!alert note title=Input source and evaluation domain are different settings
- `interface_material_inputs` identifies the data source of selected +inputs+.
- `interface` identifies the internal sidesets where the complete NEML2 evaluation occurs and where
  its +outputs+ are made available.


!alert-end!

+Valid evaluation domain.+ Interface material data is unavailable in element interiors and on
external boundaries. A NEML2 sub-block that uses `interface_material_inputs` must therefore evaluate
interfaces only:

- set `volume = false`,
- leave `boundary` empty, and
- list the internal sidesets in `interface`.

The action reports an input error if volume or boundary evaluation is also requested.

## Debugging a failed constitutive update id=dump

A NEML2 constitutive update can fail to converge for some elements -- a *recoverable* return-map failure (a Newton divergence or max-iterations in the material solve). MOOSE then cuts the time step and retries, so the exact inputs that triggered the failure are normally lost by the time the run ends. Set [!param](/NEML2/dump_inputs_on_failure) to `true` to capture them: on each failed update the executor serializes the whole local batch of NEML2 input tensors (strains, temperature, old state, model parameters, ...) to a per-rank TorchScript file `<model>_count<c>_rank<r>.pt`.

The counter `<c>` is advanced collectively, so it is identical on every rank for a given failed update; since MOOSE streams only rank 0 to the console, the reported message names the `<model>_count<c>_rank_*.pt` glob (one file per failing rank) along with the time step, `execute_on` flag, and nonlinear iteration for context.

Each file can be loaded offline with `torch.jit.load` -- its buffers are the model's input variables (characters that are invalid in identifiers, such as the `~` in old-state lag names, are replaced by `_`) -- so the model can be re-evaluated on exactly the failing batch and the divergence diagnosed independently of MOOSE. This is a debugging aid; leave it off (the default) for production runs.

To make that diagnosis near-zero-boilerplate, NEML2 can attach a *failure context* to the recoverable `ConvergenceError` a non-converged constitutive update raises. Set the `NEML2_CAPTURE_SOLVE_FAILURE` environment variable before the failing solve and the exception carries two extra attributes:

- `converged_mask` -- a per-batch-entry boolean tensor, `True` where that quadrature point converged. Isolating *which* points diverged is then a single `(~e.converged_mask).nonzero()`, rather than re-running each entry as its own size-1 batch.
- `unknowns` -- a `{unknown-variable name -> best-effort iterate}` map: the state the Newton solve got stuck at, ready to inspect. Each value is a NEML2-typed tensor when replaying an eager model, or a plain `torch.Tensor` for a compiled one; both carry the dynamic-batch leading dim.

The capture is identical whether you load the eager model `.i` or the `<model>_aoti.i` compiled stub, and identical to what MOOSE sees at runtime. It is off by default because it costs an extra masked re-solve on each failure; the boilerplate below turns it on at import time.

The following boilerplate (1) loads a dumped file and maps its buffers back onto the model's inputs, and (2) re-runs the model on the whole failing batch to reproduce the failure and read the failing entries + stuck state off the exception (export `NEML2_LOGS="newton=info"` to additionally print the per-iteration residual history):

!listing test/tests/neml2/debug_dumped_inputs.py
         start=import os
         end=class DumpedInputReplayTest
         include-end=False
         language=python
         caption=Re-evaluate a NEML2 model on a dumped failing batch and read the failure context (from [!param](/NEML2/dump_inputs_on_failure) with `NEML2_CAPTURE_SOLVE_FAILURE`).

!syntax parameters /NEML2/NEML2ActionCommon

These input parameters correspond to the sub-blocks under the `[NEML2]` block. The usage of the `[NEML2]` block is explained in details in the [NEML2 syntax](syntax/NEML2/index.md) documentation.

!if-end!

!else

!include neml2/neml2_warning.md
