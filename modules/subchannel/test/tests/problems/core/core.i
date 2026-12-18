# Seven-position hexagonal core of the 7-pin assembly of assembly.i. The assemblies are not
# coupled, so each one must reproduce the single assembly of assembly.i.
pin_pitch = 0.027813
inlet = 'inlet_0 inlet_1 inlet_2 inlet_3 inlet_4 inlet_5 inlet_6'
assembly = 6

!include scm.i

[TriSubChannelMesh]
  [assembly]
    type = SCMTriAssemblyMeshGenerator
    nrings = 2
    n_cells = 20
    heated_length = ${core_length}
    flat_to_flat = 0.0769620
    pin_diameter = ${pin_diameter}
    pitch = ${pin_pitch}
    dwire = 0.0
    hwire = 0.0
  []
  [duct]
    type = SCMTriDuctMeshGenerator
    input = assembly
    nrings = 2
    n_cells = 20
    flat_to_flat = 0.0769620
    heated_length = ${core_length}
    pitch = ${pin_pitch}
  []
  [core]
    type = SCMTriCoreMeshGenerator
    inputs = 'duct'
    # The duct is 0.077 m across its flats; 0.08 m leaves a gap between neighboring ducts
    assembly_pitch = 0.08
    pattern = '0 0;
              0 0 0;
               0 0'
  []
[]
