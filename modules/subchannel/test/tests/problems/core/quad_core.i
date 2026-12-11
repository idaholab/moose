# Two by two square core that alternates the 3x3 and the 4x4 assemblies of quad_assembly.i, each
# with its own power and radial profile. The assemblies are not coupled, so each one must reproduce
# the single assembly of its type.
inlet = 'inlet_0 inlet_1 inlet_2 inlet_3'
assembly = 3
center = 4
# Assemblies 0 and 3 are 3x3 and 1 and 2 are 4x4
power = '8000 24000 24000 8000'
profile = 'power_4_pins.txt power_9_pins.txt power_9_pins.txt power_4_pins.txt'

!include quad_scm.i

[QuadSubChannelMesh]
  [small]
    type = SCMQuadAssemblyMeshGenerator
    nx = 3
    ny = 3
    n_cells = 10
    pitch = ${pitch}
    pin_diameter = ${pin_diameter}
    side_gap = ${side_gap}
    heated_length = ${length}
  []
  [small_duct]
    type = SCMQuadDuctMeshGenerator
    input = small
    nx = 3
    ny = 3
    n_cells = 10
    pitch = ${pitch}
    side_gap = ${side_gap}
    heated_length = ${length}
  []
  [large]
    type = SCMQuadAssemblyMeshGenerator
    nx = 4
    ny = 4
    n_cells = 10
    pitch = ${pitch}
    pin_diameter = ${pin_diameter}
    side_gap = ${side_gap}
    heated_length = ${length}
  []
  [large_duct]
    type = SCMQuadDuctMeshGenerator
    input = large
    nx = 4
    ny = 4
    n_cells = 10
    pitch = ${pitch}
    side_gap = ${side_gap}
    heated_length = ${length}
  []
  [core]
    type = SCMQuadCoreMeshGenerator
    inputs = 'small_duct large_duct'
    # The 4x4 duct is 3 pitches plus 2 side gaps, 0.047 m, wide
    assembly_pitch = 0.06
    pattern = '0 1;
               1 0'
  []
[]
