# The circle with the monolithic conservative level set of Quezada de Luna et al. (2019): the unknown is a signed
# distance, positive inside the circle, and its smoothed sign is conserved.
# Set n on the command line (n=128) to refine the mesh.
n = 64
h = ${fparse 1 / n}
epsilon = ${fparse 1.5 * h}
# lambda = h / max|d_0 - mean(d_0)|, with max|d_0 - mean(d_0)| = 0.383, computed on a fine grid
lambda = ${fparse h / 0.383}

[Mesh]
  type = GeneratedMesh
  dim = 2
  xmin = 0
  xmax = 1
  ymin = 0
  ymax = 1
  nx = ${n}
  ny = ${n}
[]

[Variables/distance]
[]

[AuxVariables]
  [velocity]
    family = LAGRANGE_VEC
  []
  [normal]
    family = LAGRANGE_VEC
  []
[]

[ICs]
  [distance]
    type = FunctionIC
    variable = distance
    function = '0.15 - sqrt((x - 0.5)^2 + (y - 0.5)^2)'
  []
  [vel_ic]
    type = VectorFunctionIC
    variable = velocity
    function = velocity_func
  []
[]

[Functions]
  [vx]
    type = ParsedFunction
    expression = '3'
  []
  [vy]
    type = ParsedFunction
    expression = '3'
  []
  # The velocity as a vector, for the velocity variable that the CFL condition reads
  [velocity_func]
    type = ParsedVectorFunction
    symbol_names = 'vx vy'
    symbol_values = 'vx vy'
    expression_x = 'vx'
    expression_y = 'vy'
  []
[]

# The exact velocity at the quadrature points, for LevelSetSignAdvection (see its documentation)
[FunctorMaterials/velocity_exact]
  type = ADGenericVectorFunctorMaterial
  prop_names = velocity_exact
  prop_values = 'vx vy 0'
[]

[BCs/Periodic]
  [all]
    variable = distance
    auto_direction = 'x y'
  []
[]

[UserObjects/normal]
  type = LevelSetNodalNormal
  level_set = distance
  normal = normal
  normalization = gradient_magnitude
[]

[Kernels]
  [time]
    type = LevelSetSignTimeDerivative
    variable = distance
    epsilon = ${epsilon}
  []
  [advection]
    type = LevelSetSignAdvection
    variable = distance
    velocity = velocity_exact
    epsilon = ${epsilon}
  []
  [penalty]
    type = LevelSetDistancePenalty
    variable = distance
    normal = normal
    lambda = ${lambda}
  []
[]

[Postprocessors]
  [area]
    type = LevelSetVolume
    threshold = 0
    variable = distance
    location = outside
    execute_on = 'initial timestep_end'
  []
  [cfl]
    type = LevelSetCFLCondition
    velocity = velocity
    execute_on = 'initial'
  []
[]

[Executioner]
  type = Transient
  solve_type = NEWTON
  start_time = 0
  end_time = 1
  scheme = crank-nicolson
  nl_abs_tol = 1e-12
  # Each fixed-point iteration recomputes the normal from the last solve: the mid-step normal of Quezada de Luna et al.
  fixed_point_min_its = 4
  fixed_point_max_its = 4
  disable_fixed_point_residual_norm_check = true
  accept_on_max_fixed_point_iteration = true
  petsc_options_iname = '-pc_type -pc_factor_mat_solver_type'
  petsc_options_value = 'lu       superlu_dist'
  [TimeStepper]
    type = PostprocessorDT
    postprocessor = cfl
    scale = 0.8
  []
[]

[Outputs]
  csv = true
  exodus = true
[]
