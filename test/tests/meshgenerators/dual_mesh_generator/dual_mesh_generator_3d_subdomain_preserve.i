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
  [mycart]
    type = CartesianMeshGenerator
    dim = 3
    dx = '3 3'
    dy = '4 4'
    dz = '5 5'
    subdomain_id = '1 2
                    3 4

                    5 6
                    7 8'
  []

  [myDualGen]
    type = DualMeshGenerator
    input = mycart
    dual_mesh_type = barycentric
    concave_treatment = 'split polycut netgen'
    preserve_primal_subdomains = '3'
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
  [volume_preserved_primal]
    type = VolumePostprocessor
    block = 3
  []
  [area_left]
    type = AreaPostprocessor
    boundary = left
  []
  [area_top]
    type = AreaPostprocessor
    boundary = top
  []
  [area_front]
    type = AreaPostprocessor
    boundary = front
  []
[]

[Outputs]
  csv = true
[]
