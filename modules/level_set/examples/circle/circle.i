# The mesh is n by n elements, of size h = 1 / n, and the interface width, epsilon, spans 0.75 elements.
# Set n on the command line (n=128) to refine the mesh.
n = 64
epsilon = ${fparse 0.75 / n}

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

[Variables]
  [phi]
  []
[]

[AuxVariables]
  [velocity]
    family = LAGRANGE_VEC
  []
[]

[ICs]
  [phi_ic]
    type = FunctionIC
    function = phi_exact
    variable = phi
  []
  [vel_ic]
    type = VectorFunctionIC
    variable = velocity
    function = velocity_func
  []
[]

[Functions]
  [phi_exact]
    type = LevelSetOlssonBubble
    epsilon = ${epsilon}
    center = '0.5 0.5 0'
    radius = 0.15
  []
  [velocity_func]
    type = ParsedVectorFunction
    expression_x = '3'
    expression_y = '3'
  []
[]

[BCs]
  [Periodic]
    [all]
      variable = phi
      auto_direction = 'x y'
    []
  []
[]

[Kernels]
  [time]
    type = TimeDerivative
    variable = phi
  []

  [advection]
    type = LevelSetAdvection
    velocity = velocity
    variable = phi
  []
[]

[Postprocessors]
  [area]
    type = LevelSetVolume
    threshold = 0.5
    variable = phi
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
  solve_type = PJFNK
  start_time = 0
  end_time = 1
  scheme = crank-nicolson
  petsc_options_iname = '-pc_type -sub_pc_type'
  petsc_options_value = 'asm      ilu'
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
