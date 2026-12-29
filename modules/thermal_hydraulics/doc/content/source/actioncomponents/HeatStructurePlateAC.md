# HeatStructurePlateAC

`HeatStructurePlateAC` is the [ActionComponent.md] version of the
[HeatStructurePlate](HeatStructurePlate.md) component, used with `type = HeatStructurePlate` in the
`[ActionComponents]` block. See [HeatStructurePlate](HeatStructurePlate.md) for its documentation.

[fig:heat_structure_plate] shows the geometry and discretization of the plate. The symbols
map to the following parameters:

- $L_i$: entry $i$ of [!param](/ActionComponents/HeatStructurePlate/length), the length of each
  axial section, discretized into the number of elements given by entry $i$ of
  [!param](/ActionComponents/HeatStructurePlate/n_elems),
- $w_j$: entry $j$ of [!param](/ActionComponents/HeatStructurePlate/widths), the width of each
  transverse region, discretized into the number of elements given by entry $j$ of
  [!param](/ActionComponents/HeatStructurePlate/n_part_elems), and
- $d$: [!param](/ActionComponents/HeatStructurePlate/depth), the dimension of the plate in the third
  direction.

!media modules/thermal_hydraulics/media/heat_structure_plate/heat_structure_plate.svg
       id=fig:heat_structure_plate
       caption=Geometry and discretization of a heat structure plate with two axial sections and two transverse regions. Heavy lines separate the sections and regions, and light lines separate the elements within each.
       style=width:50%;display:block;margin-left:auto;margin-right:auto;text-align:center;
