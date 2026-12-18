# A circle rotated about the center of a square by a flow that crosses every side, with the monolithic
# conservative level set; the boundary flux keeps the integral of the smoothed sign, the mass, constant.
n = 24
h = ${fparse 1 / n}
epsilon = ${fparse 1.5 * h}
# lambda = h / max|d_0 - mean(d_0)|, with max|d_0 - mean(d_0)| = 0.442, computed on a fine grid
lambda = ${fparse h / 0.442}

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
  function = '0.15 - sqrt((x - 0.5)^2 + (y - 0.7)^2)'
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
  expression_x = '2*pi*(0.5-y)'
  expression_y = '2*pi*(x-0.5)'
[]

[BCs/flux]
  type = LevelSetSignAdvectionBC
  variable = distance
  velocity = velocity
  epsilon = ${epsilon}
  boundary = 'left right top bottom'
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
