# Two-assembly hexagonal core: a ducted 19-pin assembly at the center and a 7-pin assembly without a
# duct at y = 0.52 m
[GlobalParams]
  n_cells = 2
  heated_length = 1.0
  pitch = 0.13
[]

[TriSubChannelMesh]
  [ducted]
    type = SCMTriAssemblyMeshGenerator
    nrings = 3
    flat_to_flat = 0.6
    pin_diameter = 0.1
    dwire = 0.03
    hwire = 0.3
  []
  [ducted_duct]
    type = SCMTriDuctMeshGenerator
    input = ducted
    nrings = 3
    flat_to_flat = 0.6
  []
  [bare]
    type = SCMTriAssemblyMeshGenerator
    nrings = 2
    flat_to_flat = 0.4
    pin_diameter = 0.1
    dwire = 0.03
    hwire = 0.3
  []
  [core]
    type = SCMTriCoreMeshGenerator
    inputs = 'ducted_duct bare'
    # Neighboring 0.6 m and 0.4 m ducts touch at a 0.5 m pitch
    assembly_pitch = 0.52
    pattern = '-1 -1;
             -1 0 1;
               -1 -1'
  []
[]
