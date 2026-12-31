# Square polygon with an additional node in the middle of its right side, which
# makes three of its consecutive vertices colinear while the polygon stays planar
[Mesh]
  [square_with_colinear_vertex]
    type = ElementGenerator
    nodal_positions = '0 0 0
                       2 0 0
                       2 1 0
                       2 2 0
                       0 2 0'
    element_connectivity = '0 1 2 3 4'
    elem_type = 'C0POLYGON'
  []
  [diag]
    type = MeshDiagnosticsGenerator
    input = square_with_colinear_vertex
    check_polygons = INFO
  []
[]
