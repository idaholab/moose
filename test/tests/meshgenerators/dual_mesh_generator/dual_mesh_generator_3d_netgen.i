# The dual cells of this mesh are tetrahedralized by NetGen, and how many cells that leaves is not
# reproducible across platforms: this mesh came out with 1523 elements on one and 1603 on another,
# both of them conforming and both filling the same volume. Comparing the mesh against a gold file
# pins down a count the construction does not control, so what is checked instead is the volume it
# fills, which it does, together with the mesh diagnostics below, which are errors.
[Mesh]
    [sphere]
        type = SphereMeshGenerator
        nr = 2
        radius = 2
        n_smooth = 1
    []

    [myDualGen]
        type = DualMeshGenerator
        input = sphere
        dual_mesh_type = barycentric
        concave_treatment = 'split polycut netgen'
    []

  [myDiagnosticGenerator]
    type = MeshDiagnosticsGenerator
    input = myDualGen
    examine_element_overlap = ERROR
    examine_element_volumes = ERROR
    minimum_element_volumes = 0
    examine_non_conformality = ERROR
    examine_nonconforming_faces = ERROR
  []
[]

[Problem]
  solve = false
[]

[Executioner]
  type = Steady
[]

[Postprocessors]
  [volume]
    type = VolumePostprocessor
  []
[]

[Outputs]
  csv = true
[]
