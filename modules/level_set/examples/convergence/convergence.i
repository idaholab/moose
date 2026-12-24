# The L2 error of a smooth solution advected across a periodic square, run by test.py with Mesh/uniform_refine.
# dt = c h^(3/2), so Crank-Nicolson's O(dt^2) = O(h^3) error does not limit the h^3 rate of second-order elements.
T = 0.5
c = 0.5

[Mesh]
  type = GeneratedMesh
  dim = 2
  xmin = 0
  xmax = 1
  ymin = 0
  ymax = 1
  nx = 4
  ny = 4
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
    function = exact
    variable = phi
  []
  [vel_ic]
    type = VectorFunctionIC
    variable = velocity
    function = velocity_func
  []
[]

[Functions]
  [exact]
    type = ParsedFunction
    expression = 'sin(pi * (x - t))^2 * sin(pi * (y - t))^2'
  []
  [velocity_func]
    type = ParsedVectorFunction
    expression_x = '1'
    expression_y = '1'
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
  active = 'time advection'
  [time]
    type = TimeDerivative
    variable = phi
  []
  [advection]
    type = LevelSetAdvection
    velocity = velocity
    variable = phi
  []
  [time_supg]
    type = LevelSetTimeDerivativeSUPG
    velocity = velocity
    variable = phi
  []
  [advection_supg]
    type = LevelSetAdvectionSUPG
    velocity = velocity
    variable = phi
  []
[]

[Postprocessors]
  [h]
    type = AverageElementSize
    execute_on = 'initial timestep_end'
  []
  [error]
    type = ElementL2Error
    variable = phi
    function = exact
    execute_on = 'initial timestep_end'
  []
  [dt]
    type = ParsedPostprocessor
    expression = '${c} * h^1.5'
    pp_names = h
    execute_on = 'initial timestep_end'
  []
[]

[Executioner]
  type = Transient
  scheme = crank-nicolson
  solve_type = NEWTON
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
  nl_abs_tol = 1e-12
  start_time = 0
  end_time = ${T}
  [TimeStepper]
    type = PostprocessorDT
    postprocessor = dt
  []
[]

[Outputs]
  csv = true
[]
