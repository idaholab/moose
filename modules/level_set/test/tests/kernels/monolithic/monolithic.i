# A circle advected diagonally across a periodic square by the monolithic conservative level set. The
# unknown is a signed distance, and the integral of its smoothed sign, the mass, is conserved.
n = 24
h = ${fparse 1 / n}
epsilon = ${fparse 1.5 * h}
# lambda = h / max|d_0 - mean(d_0)|, with max|d_0 - mean(d_0)| = 0.382, computed on a fine grid
lambda = ${fparse h / 0.382}

[Mesh]
  type = GeneratedMesh
  dim = 2
  xmax = 1
  ymax = 1
  nx = ${n}
  ny = ${n}
  elem_type = QUAD9
[]

[Variables/distance]
[]

[ICs/distance]
  type = FunctionIC
  variable = distance
  function = '0.15 - sqrt((x - 0.5)^2 + (y - 0.5)^2)'
[]

[AuxVariables]
  [velocity]
    family = LAGRANGE_VEC
  []
  [normal]
    family = LAGRANGE_VEC
  []
[]

[AuxKernels/velocity]
  type = VectorFunctionAux
  variable = velocity
  function = velocity_func
  execute_on = 'INITIAL TIMESTEP_BEGIN'
[]

[Functions/velocity_func]
  type = ParsedVectorFunction
  expression_x = '1'
  expression_y = '1'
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
    velocity = velocity
    epsilon = ${epsilon}
  []
  [penalty]
    type = LevelSetDistancePenalty
    variable = distance
    normal = normal
    lambda = ${lambda}
  []
[]

[Materials/sign]
  type = ADParsedMaterial
  property_name = sign
  coupled_variables = distance
  expression = 'if(distance <= -${epsilon}, -1, if(distance >= ${epsilon}, 1, distance / ${epsilon} + sin(pi * distance / ${epsilon}) / pi))'
  constant_names = pi
  constant_expressions = 3.14159265358979323846
[]

[Postprocessors]
  [area]
    type = LevelSetVolume
    threshold = 0
    variable = distance
    location = outside
    execute_on = 'INITIAL TIMESTEP_END'
  []
  # The conserved integral of the smoothed sign, at the quadrature points
  [mass]
    type = ADElementIntegralMaterialProperty
    mat_prop = sign
    execute_on = 'INITIAL TIMESTEP_END'
  []
[]

[Executioner]
  type = Transient
  solve_type = NEWTON
  scheme = crank-nicolson
  dt = 0.01
  num_steps = 5
  nl_abs_tol = 1e-12
  petsc_options_iname = '-pc_type -pc_factor_mat_solver_type'
  petsc_options_value = 'lu       superlu_dist'
  # Each fixed-point iteration recomputes the normal from the last solve: the mid-step normal of Quezada de Luna et al.
  fixed_point_min_its = 2
  fixed_point_max_its = 2
  disable_fixed_point_residual_norm_check = true
  accept_on_max_fixed_point_iteration = true
[]

[Outputs]
  csv = true
[]
