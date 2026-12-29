# Heated hexagonal graphite prism with a ZrC-coated coolant channel (SI units).
# The bottom face is a symmetry plane; the pins only remove rigid-body motion.

[GlobalParams]
  displacements = 'disp_x disp_y disp_z'
[]

[Mesh]
  [hex]
    type = PolygonConcentricCircleMeshGenerator
    num_sides = 6
    num_sectors_per_side = '4 4 4 4 4 4'
    polygon_size = 5e-3
    polygon_size_style = radius
    flat_side_up = true # puts two corners on the x axis
    ring_radii = '1.5e-3 1.6e-3'
    ring_intervals = '1 2'
    ring_block_names = 'void coating'
    background_intervals = 4
    background_block_names = 'graphite'
  []
  [channel]
    type = BlockDeletionGenerator
    input = hex
    block = 'void'
    new_boundary = 'channel_wall'
  []
  [extrude]
    type = AdvancedExtruderGenerator
    input = channel
    direction = '0 0 1'
    heights = '0.01'
    num_layers = '4'
    bottom_boundary = 'bottom'
    top_boundary = 'top'
  []
  [pin_x]
    type = ExtraNodesetGenerator
    input = extrude
    new_boundary = 'pin_x'
    coord = '5e-3 0 0'
  []
  [pin_y]
    type = ExtraNodesetGenerator
    input = pin_x
    new_boundary = 'pin_y'
    coord = '5e-3 0 0; -5e-3 0 0'
  []
[]

[Variables]
  [T]
    initial_condition = 800
  []
[]

[Kernels]
  [conduction]
    type = ADHeatConduction
    variable = T
    use_displaced_mesh = false # defaults to true; match the BC and small-strain mechanics
  []
  [source]
    type = HeatSource
    variable = T
    block = 'graphite'
    value = 5e8
  []
[]

[Physics/SolidMechanics/QuasiStatic]
  [all]
    strain = SMALL
    add_variables = true
    use_automatic_differentiation = true
    eigenstrain_names = 'thermal_strain'
    generate_output = 'vonmises_stress'
  []
[]

[BCs]
  [cooling]
    type = ConvectiveHeatFluxBC
    variable = T
    boundary = 'channel_wall'
    T_infinity = 800
    heat_transfer_coefficient = 1e4
  []
  [fix_x]
    type = DirichletBC
    variable = disp_x
    boundary = 'pin_x'
    value = 0
  []
  [fix_y]
    type = DirichletBC
    variable = disp_y
    boundary = 'pin_y'
    value = 0
  []
  [fix_z]
    type = DirichletBC
    variable = disp_z
    boundary = 'bottom'
    value = 0
  []
[]

[Materials]
  [k_graphite]
    type = ADGenericConstantMaterial
    block = 'graphite'
    prop_names = 'thermal_conductivity'
    prop_values = '40'
  []
  [k_coating]
    type = ADGenericConstantMaterial
    block = 'coating'
    prop_names = 'thermal_conductivity'
    prop_values = '20'
  []
  [elasticity_graphite]
    type = ADComputeIsotropicElasticityTensor
    block = 'graphite'
    youngs_modulus = 12e9
    poissons_ratio = 0.2
  []
  [elasticity_coating]
    type = ADComputeIsotropicElasticityTensor
    block = 'coating'
    youngs_modulus = 380e9
    poissons_ratio = 0.19
  []
  [expansion_graphite]
    type = ADComputeThermalExpansionEigenstrain
    block = 'graphite'
    temperature = T
    thermal_expansion_coeff = 4.5e-6
    stress_free_temperature = 1500 # approximate coating deposition temperature
    eigenstrain_name = thermal_strain
  []
  [expansion_coating]
    type = ADComputeThermalExpansionEigenstrain
    block = 'coating'
    temperature = T
    thermal_expansion_coeff = 6.7e-6
    stress_free_temperature = 1500 # approximate coating deposition temperature
    eigenstrain_name = thermal_strain
  []
  [stress]
    type = ADComputeLinearElasticStress
  []
[]

[Postprocessors]
  [T_max]
    type = NodalExtremeValue
    variable = T
  []
  [T_wall_avg]
    type = SideAverageValue
    variable = T
    boundary = 'channel_wall'
  []
  [disp_z_top_avg]
    type = SideAverageValue
    variable = disp_z
    boundary = 'top'
  []
  [vonmises_avg_graphite]
    type = ElementAverageValue
    variable = vonmises_stress
    block = 'graphite'
  []
  [vonmises_avg_coating]
    type = ElementAverageValue
    variable = vonmises_stress
    block = 'coating'
  []
[]

[Executioner]
  type = Steady
  solve_type = NEWTON
  automatic_scaling = true
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
[]

[Outputs]
  exodus = true
  csv = true
[]
