# One ducted water assembly: the reference for each assembly of quad_core.i. 'n' selects the 3x3
# or the 4x4 assembly.
n = 3
inlet = 'inlet'
assembly = 0
# Channel 4 is the center channel of the 3x3 assembly; channel 5 is a center channel of the 4x4
center = 4
power = 8000
profile = 'power_4_pins.txt'

!include quad_scm.i

[QuadSubChannelMesh]
  [assembly]
    type = SCMQuadAssemblyMeshGenerator
    nx = ${n}
    ny = ${n}
    n_cells = 10
    pitch = ${pitch}
    pin_diameter = ${pin_diameter}
    side_gap = ${side_gap}
    heated_length = ${length}
  []
  [duct]
    type = SCMQuadDuctMeshGenerator
    input = assembly
    nx = ${n}
    ny = ${n}
    n_cells = 10
    pitch = ${pitch}
    side_gap = ${side_gap}
    heated_length = ${length}
  []
[]
