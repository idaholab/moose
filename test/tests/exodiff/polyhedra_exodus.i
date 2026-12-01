[Mesh]
  # A tetrahedron and a triangular prism, so that the Exodus "NFACED" block written below holds
  # elements with differing face counts, whose faces in turn have differing node counts.
  [tet]
    type = ElementGenerator
    nodal_positions = '0 0 0
                       1 0 0
                       0 1 0
                       0 0 1'

    polygon_faces_connectivity = '0 2 1; 0 1 3; 1 2 3; 2 0 3'
    elem_type = "C0POLYHEDRON"
    subdomain_name = 'polyhedra'
  []
  [prism]
    type = ElementGenerator
    input = 'tet'
    nodal_positions = '2 0 0
                       3 0 0
                       2 1 0
                       2 0 1
                       3 0 1
                       2 1 1'

    polygon_faces_connectivity = '0 2 1; 0 1 4 3; 1 2 5 4; 2 0 3 5; 3 4 5'
    elem_type = "C0POLYHEDRON"
    subdomain_name = 'polyhedra'
  []
[]
