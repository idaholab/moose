# Three mortar-tied problems with dual Lagrange multipliers. The multipliers are declared in an
# order rotated with respect to the primary variables, so the pairing between condensed
# multiplier dofs and primary dofs is not symmetric. The source terms differ in shape, so the
# three solutions are not multiples of each other. With an exact inner solve, VCP converges in
# one linear iteration.
[Mesh]
  [original_file_mesh]
    type = FileMeshGenerator
    file = non_conform_2blocks.e
  []
  [secondary_side]
    input = original_file_mesh
    type = LowerDBlockFromSidesetGenerator
    sidesets = '10'
    new_block_id = '100'
  []
  [primary_side]
    input = secondary_side
    type = LowerDBlockFromSidesetGenerator
    sidesets = '20'
    new_block_id = '200'
  []
[]

[Functions]
  [linear]
    type = ParsedFunction
    expression = 'x'
  []
[]

[Variables]
  [u]
    block = '1 2'
  []
  [v]
    block = '1 2'
  []
  [w]
    block = '1 2'
  []
  [lm_w]
    block = 100
    use_dual = true
  []
  [lm_u]
    block = 100
    use_dual = true
  []
  [lm_v]
    block = 100
    use_dual = true
  []
[]

[Kernels]
  [diff_u]
    type = Diffusion
    variable = u
  []
  [diff_v]
    type = Diffusion
    variable = v
  []
  [diff_w]
    type = Diffusion
    variable = w
  []
  [source_u]
    type = BodyForce
    variable = u
  []
  [source_v]
    type = BodyForce
    variable = v
    function = linear
  []
[]

[Constraints]
  [ced_u]
    type = EqualValueConstraint
    variable = lm_u
    secondary_variable = u
    primary_boundary = 20
    primary_subdomain = 200
    secondary_boundary = 10
    secondary_subdomain = 100
  []
  [ced_v]
    type = EqualValueConstraint
    variable = lm_v
    secondary_variable = v
    primary_boundary = 20
    primary_subdomain = 200
    secondary_boundary = 10
    secondary_subdomain = 100
  []
  [ced_w]
    type = EqualValueConstraint
    variable = lm_w
    secondary_variable = w
    primary_boundary = 20
    primary_subdomain = 200
    secondary_boundary = 10
    secondary_subdomain = 100
  []
[]

[BCs]
  [u]
    type = DirichletBC
    variable = u
    boundary = '30 40'
    value = 0
  []
  [v]
    type = DirichletBC
    variable = v
    boundary = '30 40'
    value = 0
  []
  [w]
    type = DirichletBC
    variable = w
    boundary = '30 40'
    value = 0
  []
[]

[Postprocessors]
  [linear_its]
    type = NumLinearIterations
  []
[]

[Preconditioning]
  [vcp]
    type = VCP
    full = true
    lm_variable = 'lm_u lm_v lm_w'
    primary_variable = 'u v w'
    preconditioner = 'LU'
    is_lm_coupling_diagonal = true
  []
[]

[Executioner]
  type = Steady
  solve_type = NEWTON
[]

[Outputs]
  csv = true
[]
