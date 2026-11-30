# A 2D cylinder component enclosed by a cavity. The enclosing line mesh is not
# written by hand: it is extracted from the perimeter of a quadrilateral mesh
# built in the [Mesh] block.
# The cylinder mesh spans x in [0, 4] and y in [-1, 1], so the enclosure leaves a
# gap on every side to mesh the cavity in.
[Mesh]
  [box]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 4
    ny = 3
    xmin = -2
    xmax = 6
    ymin = -3
    ymax = 3
  []
  [perimeter_block]
    type = LowerDBlockFromSidesetGenerator
    input = 'box'
    sidesets = 'left right top bottom'
    new_block_name = 'perimeter'
  []
  [enclosure]
    type = BlockToMeshConverterGenerator
    input = 'perimeter_block'
    target_blocks = 'perimeter'
  []
  # The [Mesh] generators only feed the cavity, they do not form a mesh of their own.
  # The cavity stitches the cylinder into its own mesh, so it is the final mesh
  final_generator = 'cavity_triangulation'
[]

[ActionComponents]
  [cyl]
    type = CylinderComponent
    dimension = 2
    radius = 1
    length = 4
    n_axial = 2
    n_radial = 2
    block = 'cyl'
  []
  [cavity]
    type = CavityComponent
    dimension = 2
    enclosing_surface_mesh_mg = 'enclosure'
    enclosed_components = 'cyl'
    block = 'cavity'
  []
[]

[Problem]
  solve = false
[]

[Executioner]
  type = Steady
[]

# The triangulation itself cannot be golded: Triangle's tie-breaks, and hence the
# triangles it returns, depend on the order the boundary nodes reach it, which varies
# with the platform. The subdomains and sidesets the cavity creates, their areas and
# lengths, and their bounding boxes are set by the geometry and survive any
# retriangulation. The bounding boxes are what distinguish a re-centered enclosure,
# which leaves every area and length unchanged.
[Reporters]
  [mesh_info]
    type = MeshInfo
    items = 'subdomains sidesets'
    subdomain_items = 'volume bounding_box'
    sideset_items = 'volume bounding_box'
  []
[]

[Outputs]
  file_base = '2D_cavity_out'
  [json]
    type = JSON
    execute_system_information_on = 'NONE'
  []
[]
