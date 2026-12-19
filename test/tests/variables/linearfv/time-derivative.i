# Time derivative of a linear finite volume variable through the functor system. The variable is
# set to u = t^2 + x, so BDF2 recovers du/dt = 2 t exactly after its first, implicit Euler, step,
# which gives du/dt = 2 t - dt. Implicit Euler gives du/dt = 2 t - dt at every step.

[Mesh]
  type = GeneratedMesh
  dim = 1
  nx = 4
[]

[Problem]
  solve = false
[]

[AuxVariables]
  [u]
    type = MooseLinearVariableFVReal
  []
  [u_dot]
    type = MooseLinearVariableFVReal
  []
[]

[AuxKernels]
  [u]
    type = FunctionAux
    variable = u
    function = 't * t + x'
    execute_on = 'INITIAL TIMESTEP_BEGIN'
  []
  [u_dot]
    type = TimeDerivativeAux
    variable = u_dot
    functor = u
    execute_on = 'TIMESTEP_END'
  []
[]

[Postprocessors]
  [u_dot_min]
    type = ElementExtremeFunctorValue
    functor = u_dot
    value_type = min
  []
  [u_dot_max]
    type = ElementExtremeFunctorValue
    functor = u_dot
    value_type = max
  []
[]

[Executioner]
  type = Transient
  dt = 0.5
  num_steps = 3
[]

[Outputs]
  csv = true
[]
