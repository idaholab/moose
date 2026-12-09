# One ducted sodium assembly with uniform pin and duct heat fluxes: the reference for each assembly
# of core.i and core_mixed.i. 'nrings' and 'duct_inner_ftf' select the 7-pin or the 19-pin assembly.
nrings = 2
pin_pitch = 0.027813
# 7-pin duct; the 19-pin duct keeps the same duct-to-pin gap
duct_inner_ftf = 0.0769620
inlet = 'inlet'
assembly = 0

!include scm.i

[TriSubChannelMesh]
  [assembly]
    type = SCMTriAssemblyMeshGenerator
    nrings = ${nrings}
    n_cells = 20
    heated_length = ${core_length}
    flat_to_flat = ${duct_inner_ftf}
    pin_diameter = ${pin_diameter}
    pitch = ${pin_pitch}
    dwire = 0.0
    hwire = 0.0
  []
  [duct]
    type = SCMTriDuctMeshGenerator
    input = assembly
    nrings = ${nrings}
    n_cells = 20
    flat_to_flat = ${duct_inner_ftf}
    heated_length = ${core_length}
    pitch = ${pin_pitch}
  []
[]
