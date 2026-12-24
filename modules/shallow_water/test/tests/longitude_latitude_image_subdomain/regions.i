# Subdomain IDs from an image in longitude and latitude: 2 in the northern hemisphere, 5 in the
# southern hemisphere west of Greenwich and 7 east of it.

[Mesh]
  [sphere]
    type = SphereSurfaceMeshGenerator
    radius = 2
    depth = 2
  []
  [regions]
    type = SWELongitudeLatitudeImageSubdomainGenerator
    input = sphere
    file = regions.png
  []
[]
