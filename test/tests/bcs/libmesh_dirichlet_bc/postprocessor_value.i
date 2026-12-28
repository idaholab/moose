# Laplace's equation with u = p on every boundary, where the postprocessor p takes its value only
# when the simulation starts. The exact solution is u = p, so avg_u should equal p.

[Mesh]
  [square]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 4
    ny = 4
    elem_type = QUAD9
  []
[]

[Variables]
  [u]
    family = HIERARCHIC
    order = SECOND
  []
[]

[Functions]
  [two]
    type = ConstantFunction
    value = 2
  []
  [bc]
    type = ParsedFunction
    expression = 'p'
    symbol_names = 'p'
    symbol_values = 'p'
  []
[]

[Kernels]
  [diff]
    type = Diffusion
    variable = u
  []
[]

[BCs]
  [all]
    type = FunctionLibmeshDirichletBC
    variable = u
    boundary = 'left right top bottom'
    function = bc
  []
[]

[Postprocessors]
  [p]
    type = FunctionValuePostprocessor
    function = two
    execute_on = INITIAL
  []
  [avg_u]
    type = ElementAverageValue
    variable = u
  []
[]

[Executioner]
  type = Steady
  solve_type = NEWTON
  nl_rel_tol = 1e-12
[]

[Outputs]
  csv = true
[]
