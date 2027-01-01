# Subdomain IDs from an image on a mesh with a refined patch. The patch starts as subdomain 5,
# which the image then assigns to the south-western region only. A sideset between the subdomains
# 2 and 5 must therefore follow the equator and not the edge of the refined patch, whose parent
# elements would otherwise keep the subdomain 5 in the northern hemisphere.

[Mesh]
  [sphere]
    type = SphereSurfaceMeshGenerator
    radius = 2
    depth = 2
  []
  [patch]
    type = ParsedSubdomainMeshGenerator
    input = sphere
    combinatorial_geometry = 'x < -0.6'
    block_id = 5
  []
  [refine]
    type = RefineBlockGenerator
    input = patch
    block = 5
    refinement = 1
  []
  [regions]
    type = SWELongitudeLatitudeImageSubdomainGenerator
    input = refine
    file = regions.png
  []
  [equator]
    type = SideSetsBetweenSubdomainsGenerator
    input = regions
    primary_block = 2
    paired_block = 5
    new_boundary = equator
  []
[]
