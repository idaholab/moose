# The circle with SUPG stabilization and reinitialization by the sub-application circle_reinit_sub.i.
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
  [advection_supg]
    type = LevelSetAdvectionSUPG
    velocity = velocity
    variable = phi
  []
  [time_supg]
    type = LevelSetTimeDerivativeSUPG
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
    execute_on = 'initial timestep_end'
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

[MultiApps]
  [reinit]
    type = LevelSetReinitializationMultiApp
    input_files = 'circle_reinit_sub.i'
    # The copy transfers need the sub-application's mesh to match this one; its pseudo-time step is epsilon / 2
    cli_args = 'Mesh/nx=${n};Mesh/ny=${n};Kernels/reinit/epsilon=${epsilon};Executioner/dt=${fparse epsilon / 2}'
    execute_on = 'timestep_end'
  []
[]

[Transfers]
  [to_sub]
    type = MultiAppCopyTransfer
    source_variable = phi
    variable = phi
    to_multi_app = reinit
    execute_on = 'timestep_end'
  []
  [to_sub_init]
    type = MultiAppCopyTransfer
    source_variable = phi
    variable = phi_0
    to_multi_app = reinit
    execute_on = 'timestep_end'
  []
  [from_sub]
    type = MultiAppCopyTransfer
    source_variable = phi
    variable = phi
    from_multi_app = reinit
    execute_on = 'timestep_end'
  []
[]

[Outputs]
  csv = true
  exodus = true
[]
