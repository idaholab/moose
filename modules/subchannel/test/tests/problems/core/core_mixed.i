# Seven-position hexagonal core that alternates the 7-pin and the 19-pin assemblies of assembly.i,
# so the solver changes assembly size between consecutive assemblies. The assemblies are not
# coupled, so each one must reproduce the single assembly of its type.
pin_pitch = 0.027813
inlet = 'inlet_0 inlet_1 inlet_2 inlet_3 inlet_4 inlet_5 inlet_6'
assembly = 6

!include scm.i

[TriSubChannelMesh]
  [small]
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
  [large]
    type = SCMTriAssemblyMeshGenerator
    nrings = 3
    n_cells = 20
    heated_length = ${core_length}
    # Same duct-to-pin gap as the 7-pin assembly
    flat_to_flat = 0.12513552911091
    pin_diameter = ${pin_diameter}
    pitch = ${pin_pitch}
    dwire = 0.0
    hwire = 0.0
  []
  [small_duct]
    type = SCMTriDuctMeshGenerator
    input = small
    nrings = 2
    n_cells = 20
    flat_to_flat = 0.0769620
    heated_length = ${core_length}
    pitch = ${pin_pitch}
  []
  [large_duct]
    type = SCMTriDuctMeshGenerator
    input = large
    nrings = 3
    n_cells = 20
    flat_to_flat = 0.12513552911091
    heated_length = ${core_length}
    pitch = ${pin_pitch}
  []
  [core]
    type = SCMTriCoreMeshGenerator
    inputs = 'small_duct large_duct'
    # Neighboring ducts are 0.077 m and 0.125 m across their flats; 0.13 m keeps them apart
    assembly_pitch = 0.13
    # Assemblies 0, 3, and 5 are 7-pin and 1, 2, 4, and 6 are 19-pin
    pattern = '0 1;
              1 0 1;
               0 1'
  []
[]
