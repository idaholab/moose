# A velocity that slows over time, 2 - t, on elements of width 0.25: the CFL time step,
# 0.25 / (2 - t), grows with every time step.
[Mesh]
  type = GeneratedMesh
  dim = 2
  nx = 4
  ny = 4
[]

[Problem]
  solve = false
[]

[AuxVariables]
  [velocity]
    family = LAGRANGE_VEC
  []
[]

[AuxKernels]
  [velocity]
    type = VectorFunctionAux
    variable = velocity
    function = velocity_func
    execute_on = 'INITIAL TIMESTEP_END'
  []
[]

[Functions]
  [velocity_func]
    type = ParsedVectorFunction
    expression_x = '2 - t'
  []
[]

[Postprocessors]
  [cfl]
    type = LevelSetCFLCondition
    velocity = velocity
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [dt]
    type = TimestepSize
  []
[]

[Executioner]
  type = Transient
  num_steps = 4
  [TimeStepper]
    type = PostprocessorDT
    postprocessor = cfl
  []
[]

[Outputs]
  csv = true
[]
