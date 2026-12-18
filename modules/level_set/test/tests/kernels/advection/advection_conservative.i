# Advects a bubble in the vortex velocity, whose divergence is zero but whose bilinear interpolant on the
# mesh is not, so the integral of phi stays constant only in conservative form.
[Mesh]
  type = GeneratedMesh
  dim = 2
  nx = 16
  ny = 16
[]

[Variables/phi]
[]

[AuxVariables/velocity]
  family = LAGRANGE_VEC
[]

[ICs]
  [phi_ic]
    type = FunctionIC
    variable = phi
    function = phi_exact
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
    epsilon = 0.03
    center = '0.5 0.75 0'
    radius = 0.15
  []
  [velocity_func]
    type = LevelSetOlssonVortex
  []
[]

[Kernels]
  [time]
    type = TimeDerivative
    variable = phi
  []
  [advection]
    type = LevelSetAdvection
    variable = phi
    velocity = velocity
    conservative_form = true
  []
[]

[Postprocessors]
  [mass]
    type = ElementIntegralVariablePostprocessor
    variable = phi
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [mass_change]
    type = ChangeOverTimePostprocessor
    postprocessor = mass
    change_with_respect_to_initial = true
    execute_on = 'INITIAL TIMESTEP_END'
  []
[]

[Executioner]
  type = Transient
  solve_type = NEWTON
  dt = 0.02
  num_steps = 10
  nl_abs_tol = 1e-14
[]

[Outputs]
  csv = true
[]
