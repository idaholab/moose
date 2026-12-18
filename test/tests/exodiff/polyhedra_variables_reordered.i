# Same mesh and fields as polyhedra_variables.i, with the prism written before the tetrahedron.
# This is compared against that input's gold file, so matching the two by element location has to
# pair elements of differing face counts across the block, which only works if each element's node
# list is gathered from its own faces.
[Mesh]
  [prism]
    type = ElementGenerator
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
  [tet]
    type = ElementGenerator
    input = 'prism'
    nodal_positions = '0 0 0
                       1 0 0
                       0 1 0
                       0 0 1'

    polygon_faces_connectivity = '0 2 1; 0 1 3; 1 2 3; 2 0 3'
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
