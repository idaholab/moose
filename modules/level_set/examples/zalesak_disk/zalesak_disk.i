# Zalesak's slotted disk, rotated once about the center of the unit square.
# The mesh is n by n elements, of size h = 1 / n, and the interface width, epsilon, spans 0.75 elements.
# Set n on the command line (n=256) to refine the mesh.
n = 128
epsilon = ${fparse 0.75 / n}

[Mesh]
  type = GeneratedMesh
  dim = 2
  xmax = 1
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

[Functions]
  [disk]
    type = LevelSetSlottedDisk
    center = '0.5 0.75 0'
    radius = 0.15
    slot_width = 0.05
    slot_depth = 0.25
  []
  [phi_exact]
    type = ParsedFunction
    expression = '1 / (1 + exp(-d / ${epsilon}))'
    symbol_names = d
    symbol_values = disk
  []
  [velocity_func]
    type = ParsedVectorFunction
    # One counterclockwise turn about (0.5, 0.5) in time 1
    expression_x = '2*pi*(0.5 - y)'
    expression_y = '2*pi*(x - 0.5)'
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

# The inflow half of each side needs phi; the disk never nears the walls, so phi = 0 on all of them
[BCs/walls]
  type = DirichletBC
  variable = phi
  boundary = 'left right top bottom'
  value = 0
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
