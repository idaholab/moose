# IncompressiblePathAction

!syntax description /PathIntegratedIncompressible/IncompressiblePathAction

## Description

`IncompressiblePathAction` creates the repetitive objects of the
[path-integrated incompressible flow model](modules/thermal_hydraulics/theory_manual/path_integrated_incompressible_model/index.md)
for a flow path divided into [!param](/PathIntegratedIncompressible/IncompressiblePathAction/segment_count)
segments, so that a flow path is described by one instance with one entry per segment
instead of several objects per segment.

The action creates the scalar variables listed below, with their initial conditions, but
not any boundary closure. The user must provide an equation for each variable that
has no kernel from this action, for example with a `ParsedODEKernel` pinning
the end-node temperatures and the reference pressure drop. This keeps the action
usable for loops and junctions, where the neighboring components set the end nodes.

### Variable naming

For an instance with [!param](/PathIntegratedIncompressible/IncompressiblePathAction/segment_offset) $o$ and
$n$ segments, the fluid temperature of segment $i$ ($i = 1, \ldots, n$) is the
variable `T<o + i>`. The variables `T<o>` and `T<o + n + 1>` are the upstream and
downstream end nodes, which are used by the first and last segment but have no kernel
from this action. The mass flow rate and reference pressure drop variables are named by
[!param](/PathIntegratedIncompressible/IncompressiblePathAction/mass_flow_rate) and
[!param](/PathIntegratedIncompressible/IncompressiblePathAction/reference_pressure_drop).

The action creates all of these variables, with initial values given by
[!param](/PathIntegratedIncompressible/IncompressiblePathAction/initial_temperatures),
[!param](/PathIntegratedIncompressible/IncompressiblePathAction/initial_mass_flow_rate), and
[!param](/PathIntegratedIncompressible/IncompressiblePathAction/initial_pressure_drop).
The entries of
[!param](/PathIntegratedIncompressible/IncompressiblePathAction/initial_temperatures)
follow the flow, from the upstream end node to the downstream end node, so there are $n + 2$ of them.

#### Chaining instances

Several instances can be combined into one system, for example to describe a flow path that splits
into parallel paths. Variables that more than one instance uses are created by only one of them:

- [!param](/PathIntegratedIncompressible/IncompressiblePathAction/upstream_temperature) and
  [!param](/PathIntegratedIncompressible/IncompressiblePathAction/downstream_temperature)
  name a variable to use instead of `T<o>` and `T<o + n + 1>`, respectively. A named end node is not
  created by the instance, and it has no entry in
  [!param](/PathIntegratedIncompressible/IncompressiblePathAction/initial_temperatures), which then
  has $n + 2$ entries minus the number of end nodes named. The user creates the named variable, for example
  as the temperature of a junction, and provides an equation for it.
- If [!param](/PathIntegratedIncompressible/IncompressiblePathAction/create_mass_flow_rate) or
  [!param](/PathIntegratedIncompressible/IncompressiblePathAction/create_pressure_drop) is `false`,
  the instance does not create that variable, and the corresponding initial value is not required.
  For instances that share a reference pressure drop, one instance creates it and the others set
  [!param](/PathIntegratedIncompressible/IncompressiblePathAction/create_pressure_drop) to `false`.

The variable names `T<o + i>` must be distinct between instances, which is what
[!param](/PathIntegratedIncompressible/IncompressiblePathAction/segment_offset) is for.

The prescribed wall temperatures of
[!param](/PathIntegratedIncompressible/IncompressiblePathAction/wall_temperatures) are not created
and must be declared and set by the user, as must any potential secondary-side variables.

Segment properties are given as vectors with one entry per segment, in flow order. Each entry is a
functor, so a number or the name of a functor may be given.

### Created objects

- A momentum kernel for the whole path. If
  [!param](/PathIntegratedIncompressible/IncompressiblePathAction/operate_on_mass) is `true`, this is an
  [ADIncompressibleMomentumSPScalarKernel](ADIncompressibleMomentumSPScalarKernel.md) on the mass flow rate,
  with an [ADScalarTimeDerivative](ADScalarTimeDerivative.md). Otherwise it is an
  [ADCoupledPressureIncompressibleMomentumSPScalarKernel](ADCoupledPressureIncompressibleMomentumSPScalarKernel.md)
  on the reference pressure drop, with a [CoupledODETimeDerivative](CoupledODETimeDerivative.md)
  of the mass flow rate. The mass flow rate must then be determined by another equation, such as
  the momentum equation of another path that forms a closed loop with the first.
  The vectors [!param](/PathIntegratedIncompressible/IncompressiblePathAction/height_changes),
  [!param](/PathIntegratedIncompressible/IncompressiblePathAction/forms_losses),
  [!param](/PathIntegratedIncompressible/IncompressiblePathAction/pump_pressures), and
  [!param](/PathIntegratedIncompressible/IncompressiblePathAction/roughnesses) are optional,
  and an omitted vector is taken as zero in every segment.
- For each segment, an [ADIncompressibleEnergySPScalarKernel](ADIncompressibleEnergySPScalarKernel.md) and an
  [ADScalarTimeDerivative](ADScalarTimeDerivative.md) on the segment temperature.
- For each segment, an [ADDittusBoelterHTCFunctorMaterial](ADDittusBoelterHTCFunctorMaterial.md)
  named `<instance name>_htc<i>`, which supplies the heat transfer coefficient used by the energy kernel
  and, with wall conjugate heat transfer, by the inner wall kernel.

The energy kernels and the wall kernels use the segment-averaged bulk temperature
([!param](/ScalarKernels/ADIncompressibleEnergySPScalarKernel/use_fluid_node_temp) is `false`).
The parameter [!param](/PathIntegratedIncompressible/IncompressiblePathAction/is_implicit) is passed to every kernel.

### End-node closures

Each end node used by an instance needs exactly one equation, which the user provides, because the
action creates none. A variable without a kernel fails the kernel coverage check, and a variable with
two equations converges to a wrong answer. The end node of a segment enters its energy kernel
through an upwind weight that follows the sign of the mass flow rate. With positive flow only the
upstream end node affects the solution, and the downstream end node needs an equation only so that it
is determined. With reversed flow the two roles swap, so every closure below that assumes a flow
direction applies to forward flow only.

#### Pinned values

An inlet temperature, the reference pressure drop, or a prescribed wall temperature is held with a
[ParsedODEKernel](ParsedODEKernel.md) of the form `T0 - <value>`, as in the first example below. The outlet of a path
with nothing downstream is closed with a copy of the last segment, `T<o + n + 1> - T<o + n>`. This
closure does not enter the solution in forward flow.

#### Junctions

A junction temperature is a user-created scalar variable, named in
[!param](/PathIntegratedIncompressible/IncompressiblePathAction/downstream_temperature) of the instances
that flow into it and in
[!param](/PathIntegratedIncompressible/IncompressiblePathAction/upstream_temperature) of the instances
that flow out of it, with one `ParsedODEKernel` that sets its value. Whether a junction splits or merges, it takes
the flow-weighted mean of the segments that flow into the junction,
\begin{equation}
T_J = \frac{\sum_k a_k T_k}{\sum_k a_k}, \quad a_k = \sigma_k \dot{m}_k + \frac{\dot{m}_k^2}{\sqrt{\dot{m}_k^2 + \epsilon}},
\end{equation}
where $T_k$ is the temperature of the segment of branch $k$ that is adjacent to the junction (the last
segment of an instance that names the junction as its downstream end node, and the first segment of an instance
that names it as its upstream end node). The sign $\sigma_k$ is $+1$ for the former and $-1$ for the
latter. The second term smooths $|\dot{m}_k|$ with $\epsilon = 10^{-8}$ kg$^2$/s$^2$, the value of
[ADIncompressibleEnergySPScalarKernel](ADIncompressibleEnergySPScalarKernel.md), so $a_k$ is twice the
mass flow rate into the junction and is near zero for a branch that flows out of it. This form holds in both flow directions, and a split, where one branch supplies all of the inflow,
is the case that reduces to the temperature of that branch. For example, for a junction `Tsplit` that
the heated instance `mH` flows into and the cooled instances `m1` and `m2` flow out of,
the expression of the `ParsedODEKernel` is

```
Tsplit - ((mH + mH^2 / sqrt(mH^2 + 1e-8)) * T11 + (-m1 + m1^2 / sqrt(m1^2 + 1e-8)) * T21 +
          (-m2 + m2^2 / sqrt(m2^2 + 1e-8)) * T31) /
         ((mH + mH^2 / sqrt(mH^2 + 1e-8)) + (-m1 + m1^2 / sqrt(m1^2 + 1e-8)) +
          (-m2 + m2^2 / sqrt(m2^2 + 1e-8)))
```

The expression is smooth through zero flow, but it is ill-conditioned if no branch flows into the
junction. Mass conservation is a separate equation on one of the mass flow rate
variables, such as `mH - m1 - m2 - m3 - m4`, and not one equation per junction. The example at the end
of this page uses this form for both of its junctions.

#### Loops

A loop is closed by naming the same junction variable as the downstream end node of the last instance and
the upstream end node of the first instance, so that the outlet of the path becomes its inlet. The user
sets that variable as for a junction. The reference
pressure drop must be held by one equation: either pinned, or the unknown that the loop momentum
balance determines when an instance has
[!param](/PathIntegratedIncompressible/IncompressiblePathAction/operate_on_mass) `false`, as in the
example at the end of this page. Instances in series use the same naming, with
[!param](/PathIntegratedIncompressible/IncompressiblePathAction/create_mass_flow_rate) and
[!param](/PathIntegratedIncompressible/IncompressiblePathAction/create_pressure_drop) `false` on
every instance after the first, and with the junction between two instances named by both, as in the
test `series_blocks.i`.

### Pipe wall

If [!param](/PathIntegratedIncompressible/IncompressiblePathAction/pipe_wall_CHT) is `false`, the wall
temperature of each segment is the variable given in
[!param](/PathIntegratedIncompressible/IncompressiblePathAction/wall_temperatures), which must have one entry per segment and is
not solved by this action.

If it is `true`, the wall of each segment is modeled with an inner node `Tw<o + i>` and an outer node
`Two<o + i>`, which the action creates with the initial values
[!param](/PathIntegratedIncompressible/IncompressiblePathAction/initial_inner_wall_temperatures) and
[!param](/PathIntegratedIncompressible/IncompressiblePathAction/initial_outer_wall_temperatures).
The action then creates, for each segment,

- an [ADPipeInnerWallTemperatureScalarKernel](ADPipeInnerWallTemperatureScalarKernel.md) on the inner node,
- an outer wall kernel on the outer node, selected by
  [!param](/PathIntegratedIncompressible/IncompressiblePathAction/outer_wall_type), and
- an [ADScalarTimeDerivative](ADScalarTimeDerivative.md) for each of the two wall nodes.

Axial conduction couples the wall nodes of neighboring segments within the same layer.
The distance between neighboring nodes is the mean of the two segment lengths, which the action
provides as an [ParsedFunctorMaterial](ParsedFunctorMaterial.md) named `<instance name>_spacing<i>`.
The first and last wall nodes are their own neighbors, so no axial conduction leaves the wall.
The wall properties are given by [!param](/PathIntegratedIncompressible/IncompressiblePathAction/solid_properties),
[!param](/PathIntegratedIncompressible/IncompressiblePathAction/inner_wall_areas),
[!param](/PathIntegratedIncompressible/IncompressiblePathAction/outer_wall_areas),
[!param](/PathIntegratedIncompressible/IncompressiblePathAction/interface_perimeters), and
[!param](/PathIntegratedIncompressible/IncompressiblePathAction/wall_thicknesses), all required with
wall conjugate heat transfer and having one entry per segment.

The outer boundary options are:

- `ambient`: [ADPipeOuterWallAmbientTemperatureScalarKernel](ADPipeOuterWallAmbientTemperatureScalarKernel.md),
  which requires [!param](/PathIntegratedIncompressible/IncompressiblePathAction/T_ambient),
  [!param](/PathIntegratedIncompressible/IncompressiblePathAction/htc_ambient), and
  [!param](/PathIntegratedIncompressible/IncompressiblePathAction/ambient_perimeters).
  If [!param](/PathIntegratedIncompressible/IncompressiblePathAction/emissivity) is also given,
  an [ADPipeOuterWallRadiationScalarKernel](ADPipeOuterWallRadiationScalarKernel.md) is added to the same node.
- `heat_flux`: [ADPipeOuterWallHeatFluxScalarKernel](ADPipeOuterWallHeatFluxScalarKernel.md),
  which requires [!param](/PathIntegratedIncompressible/IncompressiblePathAction/heat_flux) and
  [!param](/PathIntegratedIncompressible/IncompressiblePathAction/heated_perimeters).
- `coupled_convective`: [ADPipeOuterWallCoupledConvectiveTemperatureScalarKernel](ADPipeOuterWallCoupledConvectiveTemperatureScalarKernel.md),
  for a secondary fluid side, which requires
  [!param](/PathIntegratedIncompressible/IncompressiblePathAction/secondary_mass_flow_rate),
  [!param](/PathIntegratedIncompressible/IncompressiblePathAction/secondary_temperatures),
  [!param](/PathIntegratedIncompressible/IncompressiblePathAction/secondary_wetted_perimeters), and
  [!param](/PathIntegratedIncompressible/IncompressiblePathAction/secondary_htcs).
  The secondary temperatures are listed from the upstream end node to the downstream end node,
  so there are $n + 2$ of them, in the flow direction of the primary side. The secondary side is
  usually another instance of this action with the same number of segments, whose temperatures are those
  listed, whose
  [!param](/PathIntegratedIncompressible/IncompressiblePathAction/wall_temperatures) are the
  outer wall nodes `Two<i>` of the primary side, and whose heat transfer coefficient functors
  `<instance name>_htc<i>` are the
  [!param](/PathIntegratedIncompressible/IncompressiblePathAction/secondary_htcs).
  The secondary side must be given a mass flow rate and a segment offset that keep its
  variable names different from those of the primary side.

## Example Input Syntax

In this example, a path of three segments with different flow areas, losses, and height changes is
solved with prescribed wall temperatures. The first instance below creates the momentum kernel, the
energy kernels and time derivatives of the three segment temperatures `T1`, `T2`, and `T3`, and the
three heat transfer coefficient functor materials.

!listing thermal_hydraulics/test/tests/actions/incompressible_path_action/heat_threeseg.i
         block=PathIntegratedIncompressible

The remaining equations are given by the user. The end nodes `T0` and `T4`, the wall
temperatures, and the reference pressure drop `dPc` are fixed with `ParsedODEKernel`s.

!listing thermal_hydraulics/test/tests/actions/incompressible_path_action/heat_threeseg.i
         block=ScalarKernels

In this example, two segments are given an inner and outer pipe wall, with convection from the
outer wall to an ambient at a fixed temperature. The action creates, in addition to the fluid objects,
the wall kernels and time derivatives of the nodes `Tw1`, `Tw2`, `Two1`, and `Two2`.

!listing thermal_hydraulics/test/tests/actions/incompressible_path_action/cht_ambient.i
         block=PathIntegratedIncompressible

In this example, the outer wall of a primary path of two segments exchanges heat with a secondary path of two
segments, which is set up by a second instance. The primary side uses
[!param](/PathIntegratedIncompressible/IncompressiblePathAction/outer_wall_type) `coupled_convective`, and
the secondary side takes the outer wall nodes of the primary side as its wall temperatures.

!listing thermal_hydraulics/test/tests/actions/incompressible_path_action/cht_secondary.i
         block=PathIntegratedIncompressible

In this example, a closed loop is built from five instances. A heated path of one segment operates on
the reference pressure drop `dPc` and has a pump, so [!param](/PathIntegratedIncompressible/IncompressiblePathAction/operate_on_mass)
is `false`. It creates `dPc` and its mass flow rate `mH`, and its end nodes are the junction
temperatures `Tmerge` and `Tsplit`, named with
[!param](/PathIntegratedIncompressible/IncompressiblePathAction/upstream_temperature) and
[!param](/PathIntegratedIncompressible/IncompressiblePathAction/downstream_temperature).

!listing thermal_hydraulics/test/tests/actions/incompressible_path_action/split_loop.i
         block=PathIntegratedIncompressible/heated

Each of four cooled paths of one segment operates on its own mass flow rate and uses the same `dPc`, which
it does not create. The upstream end node of each is `Tsplit`, and the downstream end node is `Tmerge`. The
first of them is shown here, and the other three differ only in their names and in
[!param](/PathIntegratedIncompressible/IncompressiblePathAction/segment_offset).

!listing thermal_hydraulics/test/tests/actions/incompressible_path_action/split_loop.i
         block=PathIntegratedIncompressible/cooled1

The junction variables and the heated path's mass flow rate are determined by the user. The mass flow rate
of the heated path is the sum of those of the cooled paths, and each junction temperature is the
flow-weighted mean of the temperatures of the adjacent segments that flow into it.

!listing thermal_hydraulics/test/tests/actions/incompressible_path_action/split_loop.i
         block=ScalarKernels

!syntax parameters /PathIntegratedIncompressible/IncompressiblePathAction

!syntax inputs /PathIntegratedIncompressible/IncompressiblePathAction
