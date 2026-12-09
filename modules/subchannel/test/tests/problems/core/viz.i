# 3D visualization core with the pattern and pitch of core_mixed.i, which places each 3D assembly
# over the 1D assembly with the same index. Samples the outlet of channel 0 and of the center pin
# of the 7-pin assembly 5 and the 19-pin assembly 6.
pin_pitch = 0.027813
pin_diameter = 0.024638
core_length = 1.145
assembly_pitch = 0.13
# Assemblies 5 and 6 are centered at x = assembly_pitch * cos(30 deg), y = -+assembly_pitch / 2
x_center = ${fparse assembly_pitch * sqrt(3) / 2}
# Channel 0 of a triangular assembly is centered at (pitch / 2, pitch / (2 sqrt(3))) from the
# center of the assembly, which is the center pin
x_channel = ${fparse x_center + pin_pitch / 2}
y_channel = ${fparse pin_pitch / (2 * sqrt(3))}

[Mesh]
  [small]
    type = SCMTriVisualizationAssemblyMeshGenerator
    nrings = 2
    n_cells = 20
    flat_to_flat = 0.0769620
    heated_length = ${core_length}
    pin_diameter = ${pin_diameter}
    pitch = ${pin_pitch}
  []
  [large]
    type = SCMTriVisualizationAssemblyMeshGenerator
    nrings = 3
    n_cells = 20
    flat_to_flat = 0.12513552911091
    heated_length = ${core_length}
    pin_diameter = ${pin_diameter}
    pitch = ${pin_pitch}
  []
  [core]
    type = SCMTriCoreMeshGenerator
    inputs = 'small large'
    assembly_pitch = ${assembly_pitch}
    pattern = '0 1;
              1 0 1;
               0 1'
  []
[]

[AuxVariables]
  [T]
    block = 'subchannel_0 subchannel_1 subchannel_2 subchannel_3 subchannel_4 subchannel_5 '
            'subchannel_6'
  []
  [Tpin]
    block = 'fuel_pins_0 fuel_pins_1 fuel_pins_2 fuel_pins_3 fuel_pins_4 fuel_pins_5 fuel_pins_6'
  []
[]

[Postprocessors]
  [T_center_out_5]
    type = PointValue
    variable = T
    point = '${x_channel} ${fparse y_channel - assembly_pitch / 2} ${core_length}'
  []
  [T_center_out_6]
    type = PointValue
    variable = T
    point = '${x_channel} ${fparse y_channel + assembly_pitch / 2} ${core_length}'
  []
  [Tpin_center_out_5]
    type = PointValue
    variable = Tpin
    point = '${x_center} ${fparse -assembly_pitch / 2} ${core_length}'
  []
  [Tpin_center_out_6]
    type = PointValue
    variable = Tpin
    point = '${x_center} ${fparse assembly_pitch / 2} ${core_length}'
  []
[]

[Problem]
  type = NoSolveProblem
[]

[Executioner]
  type = Transient
  num_steps = 1
[]

[Outputs]
  csv = true
[]
