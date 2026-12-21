# The same two variables under two variable-restricted time integrators as test.i, but with AD
# kernels, which take their time derivative from MooseVariableData rather than from the system's
# u_dot vector. The auxiliary variable is part of the test: the auxiliary system is handed a copy
# of every time integrator, including their variable restrictions.

[Mesh]
  type = GeneratedMesh
  dim = 2
  nx = 10
  ny = 10
[]

[Variables]
  [u][]
  [v][]
[]

[AuxVariables]
  [a]
    initial_condition = 1
  []
[]

[Kernels]
  [timeu]
    type = ADTimeDerivative
    variable = u
  []
  [timev]
    type = ADTimeDerivative
    variable = v
  []
  [diffu]
    type = ADDiffusion
    variable = u
  []
  [diffv]
    type = ADDiffusion
    variable = v
  []
  [forceu]
    type = ADBodyForce
    variable = u
    function = force
  []
  [forcev]
    type = ADBodyForce
    variable = v
    function = force
  []
[]

[Functions]
  [exact]
    type = ParsedFunction
    expression = 't^3*x*y'
  []
  [force]
    type = ParsedFunction
    expression = '3*x*y*t^2'
  []
[]

[BCs]
  [allu]
    type = FunctionDirichletBC
    variable = u
    function = exact
    boundary = 'left right top bottom'
  []
  [allv]
    type = FunctionDirichletBC
    variable = v
    function = exact
    boundary = 'left right top bottom'
  []
[]

[Executioner]
  type = Transient
  solve_type = 'NEWTON'
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'hypre'
  dt = 1
  end_time = 3
  [TimeIntegrators]
    [cn]
      type = CrankNicolson
      variables = 'u'
    []
    [ie]
      type = ImplicitEuler
      variables = 'v'
    []
  []
[]

[Postprocessors]
  [L2u]
    type = ElementL2Error
    function = exact
    variable = u
  []
  [L2v]
    type = ElementL2Error
    function = exact
    variable = v
  []
[]

[Outputs]
  csv = true
[]
