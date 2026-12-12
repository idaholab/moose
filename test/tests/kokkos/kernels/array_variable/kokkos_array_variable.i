# Solves the same problem on the components of an array variable 'u' and on the standard variables
# 'a0' and 'a1', which should give identical results component by component. 'u' is added last so
# that its component numbers extend past the variable number of the array variable itself.
[Mesh]
  [square]
    type = GeneratedMeshGenerator
    nx = 4
    ny = 4
    dim = 2
  []
[]

[Variables]
  [v]
  []
  # Distinct initial conditions make the components differ, so a component mix-up would show
  [a0]
    initial_condition = 1
  []
  [a1]
    initial_condition = 2
  []
  [u]
    components = 2
    initial_condition = '1 2'
  []
[]

[Kernels]
  [diff_v]
    type = KokkosDiffusion
    variable = v
  []
  [diff_a]
    type = KokkosDiffusion
    variables = 'a0 a1'
  []
  [diff_u]
    type = KokkosDiffusion
    variables = u
  []

  [time_v]
    type = KokkosTimeDerivative
    variable = v
  []
  [time_a]
    type = KokkosTimeDerivative
    variables = 'a0 a1'
  []
  [time_u]
    type = KokkosTimeDerivative
    variable = u
  []

  # Couples 'u' and 'a' to 'v' so that the off-diagonal Jacobian of each array component is
  # assembled
  [force_a]
    type = KokkosCoupledForce
    variables = 'a0 a1'
    v = v
    coef = 2
  []
  [force_u]
    type = KokkosCoupledForce
    variable = u
    v = v
    coef = 2
  []
[]

[Materials]
  [mat]
    type = KokkosGenericConstantMaterial
    prop_names = m
    prop_values = 3
  []
[]

[NodalKernels]
  [reaction_a]
    type = KokkosReactionNodalKernel
    variables = 'a0 a1'
  []
  [reaction_u]
    type = KokkosReactionNodalKernel
    variable = u
  []
[]

[BCs]
  [left_v]
    type = KokkosDirichletBC
    variable = v
    boundary = left
    value = 1
  []
  [right_v]
    type = KokkosDirichletBC
    variable = v
    boundary = right
    value = 0
  []

  [left_a]
    type = KokkosDirichletBC
    variables = 'a0 a1'
    boundary = left
    value = 0
  []
  [left_u]
    type = KokkosDirichletBC
    variable = u
    boundary = left
    value = 0
  []

  [right_a]
    type = KokkosNeumannBC
    variables = 'a0 a1'
    boundary = right
    value = 1
  []
  [right_u]
    type = KokkosNeumannBC
    variable = u
    boundary = right
    value = 1
  []

  [top_a]
    type = KokkosVacuumBC
    variables = 'a0 a1'
    boundary = top
  []
  [top_u]
    type = KokkosVacuumBC
    variables = u
    boundary = top
  []
[]

[AuxVariables]
  [elem_c]
    family = MONOMIAL
    order = FIRST
    components = 2
  []
  [node_c]
    components = 2
  []
  [u0]
  []
  [u1]
  []
[]

[AuxKernels]
  [u0]
    type = ArrayVariableComponent
    variable = u0
    array_variable = u
    component = 0
  []
  [u1]
    type = ArrayVariableComponent
    variable = u1
    array_variable = u
    component = 1
  []
  [elem_c]
    type = KokkosComponentAux
    variable = elem_c
  []
  [node_c]
    type = KokkosComponentAux
    variables = node_c
  []
[]

# Both differences should be zero up to the solver tolerance
[Postprocessors]
  [diff0]
    type = ElementL2Difference
    variable = a0
    other_variable = u0
  []
  [diff1]
    type = ElementL2Difference
    variable = a1
    other_variable = u1
  []
[]

# Full coupling gives each array component the same off-diagonal columns as the standard variables
[Preconditioning]
  [smp]
    type = SMP
    full = true
  []
[]

[Executioner]
  type = Transient
  dt = 0.1
  num_steps = 2
  solve_type = 'NEWTON'
[]

[Outputs]
  exodus = true
[]
