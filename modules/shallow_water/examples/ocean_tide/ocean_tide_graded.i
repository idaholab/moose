# Tides of the global ocean on a mesh that is refined toward shallow water and the coast, with
# implicit time integration. See ocean_tide_base.i for the model.
#
# The length of a tidal wave is proportional to the square root of the depth, so the shelf seas,
# bays and gulfs need smaller cells than the deep ocean. Starting from the base refinement, the
# cells are bisected once more in each of three nested bands around water shallower than 1000 m,
# 250 m and 60 m, which includes the coast. make_refinement_images.py writes the images that mark
# the bands, for a given bathymetry image and base refinement:
#
#   ./make_refinement_images.py --base-refinement 6 etopo1_10_per_degree.png refinement_6
#
# With a base refinement of 6 and the bathymetry at a tenth of a degree the cells along the coast
# have edges of about 15 km, as with 9 uniform bisections, at about an eighth of the unknowns.
# The defaults below are a coarse mesh for the bathymetry at one degree that ships with this
# example.
#
# The bisection leaves hanging nodes between cells of different size. The bands are wide enough
# that the ocean and land cells along the coast all have the smallest size: the wall boundary
# condition requires cells of equal size on both sides of the coast.

!include ocean_tide_implicit.i

refinement := 4
refinement_images = refinement_4

# distance of a node from the center of the Earth, to move the nodes added by the bisection of a
# flat cell onto the sphere
norm = 'sqrt(x^2 + y^2 + z^2)'

[Mesh]
  final_generator = coast
  [mark_1]
    type = SWELongitudeLatitudeImageSubdomainGenerator
    input = sphere
    file = ${refinement_images}_1.png
    # between the pixel values 0 and 1000 of unmarked and marked pixels
    threshold = 500
    lower_value = 0
    upper_value = 1
  []
  [refine_1]
    type = RefineBlockGenerator
    input = mark_1
    block = 1
    refinement = 1
    # larger than any cell in m^2, so that no cell is refined for its size
    max_element_volume = 1e30
  []
  [snap_1]
    type = ParsedNodeTransformGenerator
    input = refine_1
    x_function = 'x * ${radius} / ${norm}'
    y_function = 'y * ${radius} / ${norm}'
    z_function = 'z * ${radius} / ${norm}'
  []
  [mark_2]
    type = SWELongitudeLatitudeImageSubdomainGenerator
    input = snap_1
    file = ${refinement_images}_2.png
    threshold = 500
    lower_value = 0
    upper_value = 1
  []
  [refine_2]
    type = RefineBlockGenerator
    input = mark_2
    block = 1
    refinement = 1
    max_element_volume = 1e30
  []
  [snap_2]
    type = ParsedNodeTransformGenerator
    input = refine_2
    x_function = 'x * ${radius} / ${norm}'
    y_function = 'y * ${radius} / ${norm}'
    z_function = 'z * ${radius} / ${norm}'
  []
  [mark_3]
    type = SWELongitudeLatitudeImageSubdomainGenerator
    input = snap_2
    file = ${refinement_images}_3.png
    threshold = 500
    lower_value = 0
    upper_value = 1
  []
  [refine_3]
    type = RefineBlockGenerator
    input = mark_3
    block = 1
    refinement = 1
    max_element_volume = 1e30
  []
  [snap_3]
    type = ParsedNodeTransformGenerator
    input = refine_3
    x_function = 'x * ${radius} / ${norm}'
    y_function = 'y * ${radius} / ${norm}'
    z_function = 'z * ${radius} / ${norm}'
  []
  [ocean_land]
    input := snap_3
  []
[]
