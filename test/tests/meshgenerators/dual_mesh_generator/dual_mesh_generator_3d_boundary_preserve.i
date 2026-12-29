# Checks that the 3D dual mesh keeps the sidesets and nodesets of the primal mesh, both on its
# external sides and on an interface between two subdomains. The dual cells subdivide the primal
# sides, so the side counts change but the area each sideset covers must not: the areas below are
# the areas of the primal sides, 48 and 60 and 80 for the external ones and 70 for the interface.
#
# The areas are measured on a simplex conversion of the dual mesh because the finite element
# routines a side integral goes through are not implemented for C0POLYHEDRON.
[Mesh]
  [mycart]
    type = CartesianMeshGenerator
    dim = 3
    dx = '3 3'
    dy = '4 4'
    dz = '5 5'
    subdomain_id = '1 1
                    1 4

                    1 1
                    1 4'
  []

  [interface]
    type = SideSetsBetweenSubdomainsGenerator
    input = mycart
    primary_block = 1
    paired_block = 4
    new_boundary = 'interface'
  []

  [myDualGen]
    type = DualMeshGenerator
    input = interface
    dual_mesh_type = barycentric
    preserve_subdomain_interfaces = true
  []

  [simplices]
    type = ElementsToSimplicesConverter
    input = myDualGen
  []
[]

[Problem]
  solve = false
[]

[Executioner]
  type = Steady
[]

[Postprocessors]
  [area_left]
    type = AreaPostprocessor
    boundary = left
  []
  [area_right]
    type = AreaPostprocessor
    boundary = right
  []
  [area_bottom]
    type = AreaPostprocessor
    boundary = bottom
  []
  [area_top]
    type = AreaPostprocessor
    boundary = top
  []
  [area_front]
    type = AreaPostprocessor
    boundary = front
  []
  [area_back]
    type = AreaPostprocessor
    boundary = back
  []
  [area_interface]
    type = AreaPostprocessor
    boundary = interface
  []
  [nodes_left]
    type = NodalSum
    variable = unity
    boundary = left
  []
  [nodes_interface]
    type = NodalSum
    variable = unity
    boundary = interface
  []
[]

[AuxVariables]
  [unity]
    initial_condition = 1
  []
[]

[Outputs]
  csv = true
[]
