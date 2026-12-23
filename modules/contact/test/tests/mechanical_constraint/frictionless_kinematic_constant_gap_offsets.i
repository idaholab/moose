# Two steps of frictionless_kinematic_gap_offsets.i with the gap offsets of -0.01 on the
# primary and secondary sides given to MechanicalContactConstraint as numbers. The nodal area
# and constraints below take the place of the Contact action, which accepts offsets only as
# variables.
[Mesh]
  file = blocks_2d_gap_offset.e
[]

[GlobalParams]
  displacements = 'disp_x disp_y'
[]

[AuxVariables]
  [nodal_area]
  []
[]

[Functions]
  [vertical_movement]
    type = ParsedFunction
    expression = -t
  []
[]

[Physics/SolidMechanics/QuasiStatic]
  [all]
    add_variables = true
    strain = FINITE
  []
[]

[UserObjects]
  [nodal_area]
    type = NodalArea
    variable = nodal_area
    boundary = 3
    execute_on = 'initial timestep_begin'
  []
[]

[Constraints]
  [contact_x]
    type = MechanicalContactConstraint
    variable = disp_x
    primary_variable = disp_x
    component = 0
    boundary = 2
    primary = 2
    secondary = 3
    nodal_area = nodal_area
    model = frictionless
    penalty = 1e+6
    secondary_gap_offset = -0.01
    mapped_primary_gap_offset = -0.01
  []
  [contact_y]
    type = MechanicalContactConstraint
    variable = disp_y
    primary_variable = disp_y
    component = 1
    boundary = 2
    primary = 2
    secondary = 3
    nodal_area = nodal_area
    model = frictionless
    penalty = 1e+6
    secondary_gap_offset = -0.01
    mapped_primary_gap_offset = -0.01
  []
[]

[BCs]
  [left_x]
    type = DirichletBC
    variable = disp_x
    boundary = 1
    value = 0.0
  []
  [left_y]
    type = DirichletBC
    variable = disp_y
    boundary = 1
    value = 0.0
  []
  [right_x]
    type = DirichletBC
    variable = disp_x
    boundary = 4
    value = -0.02
  []
  [right_y]
    type = FunctionDirichletBC
    variable = disp_y
    boundary = 4
    function = vertical_movement
  []
[]

[Materials]
  [left]
    type = ComputeIsotropicElasticityTensor
    block = 1
    poissons_ratio = 0.3
    youngs_modulus = 1e7
  []
  [right]
    type = ComputeIsotropicElasticityTensor
    block = 2
    poissons_ratio = 0.3
    youngs_modulus = 1e6
  []
  [stress]
    type = ComputeFiniteStrainElasticStress
    block = '1 2'
  []
[]

[Executioner]
  type = Transient

  solve_type = 'PJFNK'
  # The Contact action sets this for all contact problems
  snesmf_reuse_base = false

  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'

  line_search = 'none'

  dt = 0.01
  num_steps = 2
  l_tol = 1e-6
  nl_rel_tol = 1e-10
  nl_abs_tol = 1e-8

  [Predictor]
    type = SimplePredictor
    scale = 1.0
  []
[]

[Postprocessors]
  [secondary_disp_x]
    type = NodalExtremeValue
    variable = disp_x
    boundary = 3
    value_type = min
  []
[]

[Outputs]
  csv = true
[]
