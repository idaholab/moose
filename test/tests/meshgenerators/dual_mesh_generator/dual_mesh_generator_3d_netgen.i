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
