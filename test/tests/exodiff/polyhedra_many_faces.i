phi = ${fparse (1 + sqrt(5)) / 2}
phi_inv = ${fparse 1./phi}
dx = 5

[Mesh]
  # Two dodecahedra, each with a sideset per face, merged into one sideset. That sideset then holds
  # side indices up to 11 for both elements, which is what distinguishes a correct (element, side)
  # ordering from one that packs the pair into a single integer key.
  [dodecahedron_1]
    type = ElementGenerator
    nodal_positions = '1 1 1
                       1 1 -1
                       1 -1 1
                       1 -1 -1
                       -1 1 1
                       -1 1 -1
                       -1 -1 1
                       -1 -1 -1
                       0 ${phi} ${phi_inv}
                       0 ${fparse -phi} ${phi_inv}
                       0 ${phi} ${fparse -phi_inv}
                       0 ${fparse -phi} ${fparse -phi_inv}
                       ${phi} ${phi_inv} 0
                       ${fparse -phi} ${phi_inv} 0
                       ${phi} ${fparse -phi_inv} 0
                       ${fparse -phi} ${fparse -phi_inv} 0
                       ${phi_inv} 0 ${phi}
                       ${phi_inv} 0 ${fparse -phi}
                       ${fparse -phi_inv} 0 ${phi}
                       ${fparse -phi_inv} 0 ${fparse -phi}'

    polygon_faces_connectivity = '2 9 6 18 16;
                                  2 16 0 12 14;
                                  14 12 1 17 3;
                                  7 11 3 17 19;
                                  7 11 9 6 15;
                                  2 14 3 11 9;
                                  15 13 4 18 6;
                                  18 4 8 0 16;
                                  0 8 10 1 12;
                                  1 17 19 5 10;
                                  19 5 13 15 7;
                                  13 4 8 10 5'
    elem_type = "C0POLYHEDRON"
    subdomain_name = 'polyhedra'
    create_sidesets = true
  []
  [dodecahedron_2]
    type = ElementGenerator
    input = 'dodecahedron_1'
    nodal_positions = '${fparse dx + 1} 1 1
                       ${fparse dx + 1} 1 -1
                       ${fparse dx + 1} -1 1
                       ${fparse dx + 1} -1 -1
                       ${fparse dx - 1} 1 1
                       ${fparse dx - 1} 1 -1
                       ${fparse dx - 1} -1 1
                       ${fparse dx - 1} -1 -1
                       ${fparse dx + 0} ${phi} ${phi_inv}
                       ${fparse dx + 0} ${fparse -phi} ${phi_inv}
                       ${fparse dx + 0} ${phi} ${fparse -phi_inv}
                       ${fparse dx + 0} ${fparse -phi} ${fparse -phi_inv}
                       ${fparse dx + phi} ${phi_inv} 0
                       ${fparse dx - phi} ${phi_inv} 0
                       ${fparse dx + phi} ${fparse -phi_inv} 0
                       ${fparse dx - phi} ${fparse -phi_inv} 0
                       ${fparse dx + phi_inv} 0 ${phi}
                       ${fparse dx + phi_inv} 0 ${fparse -phi}
                       ${fparse dx - phi_inv} 0 ${phi}
                       ${fparse dx - phi_inv} 0 ${fparse -phi}'

    polygon_faces_connectivity = '2 9 6 18 16;
                                  2 16 0 12 14;
                                  14 12 1 17 3;
                                  7 11 3 17 19;
                                  7 11 9 6 15;
                                  2 14 3 11 9;
                                  15 13 4 18 6;
                                  18 4 8 0 16;
                                  0 8 10 1 12;
                                  1 17 19 5 10;
                                  19 5 13 15 7;
                                  13 4 8 10 5'
    elem_type = "C0POLYHEDRON"
    subdomain_name = 'polyhedra'
    create_sidesets = true
  []
  [merge_sidesets]
    type = RenameBoundaryGenerator
    input = 'dodecahedron_2'
    old_boundary = '0 1 2 3 4 5 6 7 8 9 10 11'
    new_boundary = '100 100 100 100 100 100 100 100 100 100 100 100'
  []
[]
