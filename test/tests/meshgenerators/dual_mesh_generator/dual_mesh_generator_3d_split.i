# The dual cells of this mesh are tetrahedralized by NetGen, and how many cells that leaves is not
# reproducible across platforms: the split mesh came out with 1523 elements on one and 1603 on
# another, both conforming and both filling the same volume. Comparing the mesh against a gold file
# pins down a count the construction does not control, so what is checked instead is the volume it
# fills and the area of each sideset carried over, both of which it does control, together with the
# mesh diagnostics below, which are errors.
#
# The simplex conversion is needed because the finite element routines a volume or side integral
# goes through are not implemented for C0POLYHEDRON, and because one cell of this mesh has an
# inverted tet in its own tetrahedralization that the conversion reorients.
[Mesh]
    [myCCMG]
        type = ConcentricCircleMeshGenerator
        num_sectors = 4
        radii = '2 4 7'
        rings = '3 3 4'
        has_outer_square = false
        preserve_volumes = false
    []

    [mark_center]
        type = ParsedSubdomainMeshGenerator
        input = myCCMG
        combinatorial_geometry = 'x*x + y*y < 4.0'
        block_id = 10
    []

    [cut_center]
        type = BlockDeletionGenerator
        input = mark_center
        block = 10
    []

    [extrude]
        type = AdvancedExtruderGenerator
        input = cut_center
        direction = '0 0 1'
        heights = '5'
        num_layers = '3'
    []

    [myDualGen]
        type = DualMeshGenerator
        input = extrude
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
  [simplices]
    type = ElementsToSimplicesConverter
    input = myDiagnosticGenerator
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
  [area_outer]
    type = AreaPostprocessor
    boundary = outer
  []
[]

[Outputs]
  csv = true
[]
