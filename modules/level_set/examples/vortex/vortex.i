# The mesh is n by n elements, of size h = 1 / n, and the interface width, epsilon, spans 0.75 elements.
# Set n on the command line (n=128) to refine the mesh.
n = 64
epsilon = ${fparse 0.75 / n}

# T, the period of the vortex of Quezada de Luna et al. (2019), eq. 20b: the bubble is most stretched at t = T / 2,
# where the velocity reverses, and back to its initial shape at t = T
reverse_time = 8

[Mesh]
  type = GeneratedMesh
  dim = 2
  xmax = 1
  ymax = 1
  nx = ${n}
  ny = ${n}
  elem_type = QUAD9
[]

[AuxVariables]
  [velocity]
    family = LAGRANGE_VEC
  []
[]

[AuxKernels]
  [vec]
    type = VectorFunctionAux
    variable = velocity
    function = velocity_func
    # The velocity at the new time, for the new-time half of Crank-Nicolson's residual
    execute_on = 'INITIAL TIMESTEP_BEGIN'
  []
[]

[Variables]
  [phi]
    family = LAGRANGE
    order = FIRST
  []
[]

[Functions]
  [phi_exact]
    type = LevelSetOlssonBubble
    epsilon = ${epsilon}
    center = '0.5 0.75 0'
    radius = 0.15
  []
  [velocity_func]
    type = ParsedVectorFunction
    expression_x = '-sin(pi * x)^2 * sin(2 * pi * y) * sin(2 * pi * t / ${reverse_time})'
    expression_y = 'sin(2 * pi * x) * sin(pi * y)^2 * sin(2 * pi * t / ${reverse_time})'
  []
[]

[ICs]
  [phi_ic]
    type = FunctionIC
    function = phi_exact
    variable = phi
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
    conservative_form = true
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
  end_time = ${reverse_time}
  # Cap the CFL step, unbounded where the velocity vanishes (t = 0, T / 2, T), at its value for the peak speed, about 1
  dtmax = ${fparse 0.8 / n}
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
