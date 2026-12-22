# Two-assembly square core: a ducted 3x3 assembly at x = -0.3 m and a 3x2 assembly without a duct at
# x = 0.3 m
[GlobalParams]
  n_cells = 2
  heated_length = 1.0
  pitch = 0.13
  side_gap = 0.05
[]

[QuadSubChannelMesh]
  [ducted]
    type = SCMQuadAssemblyMeshGenerator
    nx = 3
    ny = 3
    pin_diameter = 0.1
  []
  [ducted_duct]
    type = SCMQuadDuctMeshGenerator
    input = ducted
    nx = 3
    ny = 3
  []
  [bare]
    type = SCMQuadAssemblyMeshGenerator
    nx = 3
    ny = 2
    pin_diameter = 0.1
  []
  [core]
    type = SCMQuadCoreMeshGenerator
    inputs = 'ducted_duct bare'
    assembly_pitch = 0.6
    pattern = '0 1'
  []
[]
