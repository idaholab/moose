# The mesh is large enough that, on a distributed mesh, elements ghosted by a process have
# neighbors that are remote on that process.
[Mesh]
  [cmg]
    type = CartesianMeshGenerator
    dim = 2
    dx = '10 10'
    dy = '20'
    ix = '10 10'
    iy = '20'
    subdomain_id = '1 2'
  []
  [extrude]
    type = AdvancedExtruderGenerator
    direction = '0 0 1'
    heights = '1 1'
    num_layers = '3 3'
    input = cmg
  []
  [interior]
    type = ParsedGenerateSideset
    input = extrude
    combinatorial_geometry = 'x > 0'
    included_subdomains = 1
    included_neighbors = 2
    new_sideset_name = interior
  []
  [exterior]
    type = ParsedGenerateSideset
    input = interior
    combinatorial_geometry = 'z > 0.5'
    include_only_external_sides = true
    replace = true
    new_sideset_name = top_exterior
  []
[]

[Outputs]
  exodus = true
[]
