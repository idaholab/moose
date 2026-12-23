# Tides of the global ocean with realistic bathymetry on the rotating Earth, driven by the
# tide-generating forces of the Sun and the Moon. This file holds the model shared by
# ocean_tide.i (explicit time integration) and ocean_tide_implicit.i.
#
# The mesh is the surface of the Earth in meters in the Earth-centered Earth-fixed frame (+x
# through the Greenwich meridian on the equator, +z through the north pole), and the momentum is a
# Cartesian vector (hu, hv, hw). All quantities are in SI units.
#
# The bed elevation is the ETOPO1 global relief model (NOAA National Geophysical Data Center,
# 2009, doi:10.7289/V5C8276M), averaged over cells of one degree and stored by
# make_bathymetry_image.py as a 16 bit grayscale image.
#
# The equations are solved on the block 'ocean' of all cells with a negative elevation, bounded by
# a wall along the coast, and the ocean is at least min_depth deep. The shoreline is therefore
# fixed and no cell falls dry, as is common for global tide models, whose cells are far too large
# to resolve tidal flats. The cells of the block 'land' carry no equations and only hold the
# elevation for visualization. Self-attraction and loading of the ocean tide are neglected.

# mean radius of the Earth
radius = 6.371e6
# sidereal rotation rate of the Earth in rad/s
omega = 7.292115e-5
# number of bisection steps of the icosahedron; 6 gives 81920 triangles with edges of about 120 km
refinement = 6
# Bathymetry image; its pixels should not be much larger than the mesh cells. The image at one
# degree suits refinement 6, half a degree refinement 7 and a quarter of a degree refinement 8.
bathymetry_image = etopo1_one_degree.png
# Manning roughness coefficient in s/m^(1/3), a common value for the sea bed
manning = 0.025
# Smallest depth of the ocean at rest in meters. It keeps the gravity wave speed and the friction
# bounded in the cells along the coast.
min_depth = 10

[GlobalParams]
  h = h
  hu = hu
  hv = hv
  hw = hw
  bathymetry = b
  rotation_vector = '0 0 ${omega}'
  manning_coefficient = ${manning}
  # All objects act on the ocean unless they name another block
  block = ocean
  start_datetime = '2025-09-08 00:00'
  # 1 + k2 - h2 with the degree 2 Love numbers k2 = 0.30 and h2 = 0.61 of the solid Earth, whose
  # tide reduces the force that drives the ocean tide relative to the sea bed
  body_tide_factor = 0.69
[]

[Mesh]
  [sphere]
    type = SphereSurfaceMeshGenerator
    radius = ${radius}
    depth = ${refinement}
  []
  # Subdomain 0 where the elevation is negative and 1 elsewhere. The pixel value of sea level is
  # the offset that make_bathymetry_image.py adds to the elevation.
  [ocean_land]
    type = SWELongitudeLatitudeImageSubdomainGenerator
    input = sphere
    file = ${bathymetry_image}
    threshold = 11000
    lower_value = 0
    upper_value = 1
  []
  [names]
    type = RenameBlockGenerator
    input = ocean_land
    old_block = '0 1'
    new_block = 'ocean land'
  []
  [coast]
    type = SideSetsBetweenSubdomainsGenerator
    input = names
    primary_block = ocean
    paired_block = land
    new_boundary = coast
  []
[]

[Functions]
  # elevation in meters above sea level as a function of east longitude and latitude in degrees
  [etopo]
    type = ImageFunction
    file = ${bathymetry_image}
    origin = '-180 -90 0'
    dimensions = '360 180 0'
    # offset that make_bathymetry_image.py adds to store the elevation as a positive number
    shift = -11000
  []
  [elevation]
    type = SWELongitudeLatitudeFunction
    function = etopo
  []
  # bed of the ocean
  [bed]
    type = ParsedFunction
    expression = 'min(elevation, -${min_depth})'
    symbol_names = 'elevation'
    symbol_values = 'elevation'
  []
  # ocean at rest with its surface at sea level
  [depth]
    type = ParsedFunction
    expression = '-bed'
    symbol_names = 'bed'
    symbol_values = 'bed'
  []
[]

[Variables]
  [h]
    type = MooseVariableFVReal
  []
  [hu]
    type = MooseVariableFVReal
  []
  [hv]
    type = MooseVariableFVReal
  []
  [hw]
    type = MooseVariableFVReal
  []
[]

[AuxVariables]
  # elevation of the ocean bed above sea level
  [b]
    type = MooseVariableFVReal
  []
  # elevation of the free surface above sea level
  [eta]
    type = MooseVariableFVReal
  []
  # elevation of the land above sea level, for visualization
  [land_elevation]
    type = MooseVariableFVReal
    block = land
  []
[]

[FVICs]
  [h]
    type = FVFunctionIC
    variable = h
    function = depth
  []
  [b]
    type = FVFunctionIC
    variable = b
    function = bed
  []
[]

[AuxKernels]
  [eta]
    type = ParsedAux
    variable = eta
    expression = 'h + b'
    coupled_variables = 'h b'
  []
  [land_elevation]
    type = FunctionAux
    variable = land_elevation
    function = elevation
    block = land
    execute_on = INITIAL
  []
[]

[FVKernels]
  [time_h]
    type = FVTimeKernel
    variable = h
  []
  [time_hu]
    type = FVTimeKernel
    variable = hu
  []
  [time_hv]
    type = FVTimeKernel
    variable = hv
  []
  [time_hw]
    type = FVTimeKernel
    variable = hw
  []
  [flux]
    type = SWEFVFluxKernel
    variable = h
  []
  [coriolis_hu]
    type = SWEFVCoriolisSource
    variable = hu
  []
  [coriolis_hv]
    type = SWEFVCoriolisSource
    variable = hv
  []
  [coriolis_hw]
    type = SWEFVCoriolisSource
    variable = hw
  []
  [tide_hu]
    type = SWEFVTidalForce
    variable = hu
  []
  [tide_hv]
    type = SWEFVTidalForce
    variable = hv
  []
  [tide_hw]
    type = SWEFVTidalForce
    variable = hw
  []
  [friction_hu]
    type = SWEFVFrictionSource
    variable = hu
  []
  [friction_hv]
    type = SWEFVFrictionSource
    variable = hv
  []
  [friction_hw]
    type = SWEFVFrictionSource
    variable = hw
  []
[]

[FVBCs]
  [coast]
    type = SWEFVWallBC
    variable = h
    boundary = coast
  []
[]

[Postprocessors]
  [eta_min]
    type = ElementExtremeValue
    variable = eta
    value_type = min
  []
  [eta_max]
    type = ElementExtremeValue
    variable = eta
    value_type = max
  []
  # volume of the ocean, which is conserved
  [volume]
    type = ElementIntegralVariablePostprocessor
    variable = h
  []
[]

[Outputs]
  csv = true
  print_linear_residuals = false
  [exodus]
    type = Exodus
    # one frame every half hour
    min_simulation_time_interval = 1800
  []
[]
