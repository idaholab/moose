[Mesh]
  # A tetrahedron and a triangular prism in one block, so that the face counts vary within the
  # Exodus "NFACED" block that holds them.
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

[AuxVariables]
  [nodal_var]
    order = FIRST
    family = LAGRANGE
  []
  [elemental_var]
    order = CONSTANT
    family = MONOMIAL
  []
[]

[AuxKernels]
  [nodal_var]
    type = FunctionAux
    variable = nodal_var
    function = 'x + 2*y + 3*z'
  []
  [elemental_var]
    type = FunctionAux
    variable = elemental_var
    function = '10*x'
  []
[]

[Problem]
  solve = false
[]

[Executioner]
  type = Steady
[]

[Outputs]
  exodus = true
[]
