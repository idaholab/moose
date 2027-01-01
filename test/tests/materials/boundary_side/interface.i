[Mesh]
  [mesh]
    type = CartesianMeshGenerator
    dim = 2
    dx = '1 1'
    dy = 1
    subdomain_id = '0 1'
  []
  [interface]
    type = SideSetsBetweenSubdomainsGenerator
    input = mesh
    primary_block = 0
    paired_block = 1
    new_boundary = interface
  []
[]

[Problem]
  solve = false
[]
