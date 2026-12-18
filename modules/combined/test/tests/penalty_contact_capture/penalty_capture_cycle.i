# A heated block expands across a gap towards a cold, clamped block. Closing the gap raises the gap
# conductance, which cools the heated block and opens the gap again, so the contact set of the
# penalty contact condition keeps changing between Newton iterations unless captures are limited
# per time step.
[GlobalParams]
  displacements = 'disp_x disp_y'
[]

[Mesh]
  # The primary surface extends past the secondary surface so that the secondary nodes always
  # project onto it
  [bottom]
    type = GeneratedMeshGenerator
    dim = 2
    xmin = -0.25
    xmax = 1.25
    ymax = 0.5
    boundary_name_prefix = bottom
  []
  [top]
    type = GeneratedMeshGenerator
    dim = 2
    # Three secondary nodes. With one element, the default, both secondary nodes stay in contact and
    # the solve does not cycle.
    nx = 2
    # Initial gap of 1e-3, which the thermal expansion of the bottom block closes
    ymin = 0.501
    boundary_name_prefix = top
    boundary_id_offset = 10
    subdomain_ids = 1
  []
  [combine]
    type = CombinerGenerator
    inputs = 'bottom top'
  []
[]

[Variables]
  [temp]
  []
[]

[Kernels]
  [conduction]
    type = HeatConduction
    variable = temp
  []
  [source]
    type = HeatSource
    variable = temp
    # Heats the bottom block enough to close the gap while the gap conductance is low, but not
    # enough to keep it closed once contact raises the gap conductance
    value = 3
    block = 0
  []
[]

[Physics/SolidMechanics/QuasiStatic/all]
  add_variables = true
  eigenstrain_names = thermal
  temperature = temp
[]

[Materials]
  [conductivity]
    type = HeatConductionMaterial
    # Any value: scaling it together with the heat source and the gap conductivity gives the same
    # solve
    thermal_conductivity = 1
  []
  [elasticity]
    type = ComputeIsotropicElasticityTensor
    # Well below the default penalty of 1e8, so that the penalty keeps the penetration small. Any
    # value from 1e3 to 1e7 cycles without the capture limit; the Newton iterations with it vary.
    youngs_modulus = 1e6
    poissons_ratio = 0.3
  []
  [expansion]
    type = ComputeThermalExpansionEigenstrain
    temperature = temp
    # Thermal expansion of the order of the 1e-3 gap at temperatures of order 1. With 2e-3 the gap
    # stays closed and the solve does not cycle.
    thermal_expansion_coeff = 1e-3
    stress_free_temperature = 0
    eigenstrain_name = thermal
  []
  [stress]
    type = ComputeLinearElasticStress
  []
[]

[ThermalContact]
  [gap]
    type = GapHeatTransfer
    variable = temp
    primary = bottom_top
    secondary = top_bottom
    # Low enough that the open gap, not the blocks, sets the temperature of the bottom block
    gap_conductivity = 1e-3
    # With node-based gap heat transfer the first linear solve hits a zero pivot
    quadrature = true
  []
[]

[Contact]
  [contact]
    primary = bottom_top
    secondary = top_bottom
    formulation = penalty
  []
[]

[BCs]
  [cold_top]
    type = DirichletBC
    variable = temp
    boundary = top_top
    value = 0
  []
  [fix_x]
    type = DirichletBC
    variable = disp_x
    boundary = 'bottom_bottom top_top'
    value = 0
  []
  [fix_y]
    type = DirichletBC
    variable = disp_y
    boundary = 'bottom_bottom top_top'
    value = 0
  []
[]

[Executioner]
  type = Steady
  solve_type = NEWTON
  # The default line search diverges on this problem
  line_search = none
  # Converges well above the roundoff level of the residual (about 1e-8), so that the number of
  # nonlinear iterations does not depend on the platform
  nl_abs_tol = 1e-5
  # Exact linear solves make the nonlinear iteration count independent of the partitioning
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
[]

[Postprocessors]
  [nl_its]
    type = NumNonlinearIterations
  []
[]

[Outputs]
  csv = true
[]
