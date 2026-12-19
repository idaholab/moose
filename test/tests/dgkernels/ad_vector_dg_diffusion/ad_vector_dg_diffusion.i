# The same diffusion problem solved for a MONOMIAL_VEC variable v with ADVectorDGDiffusion and for
# two MONOMIAL variables ux, uy with ADDGDiffusion: the components of v must equal ux and uy.
# Manufactured solution u = (sin(pi x) sin(pi y), x^2 - y^2), Dirichlet values imposed by penalty.

[Mesh]
  [gen]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 8
    ny = 8
  []
[]

[Variables]
  [v]
    family = MONOMIAL_VEC
    order = FIRST
  []
  [ux]
    family = MONOMIAL
    order = FIRST
  []
  [uy]
    family = MONOMIAL
    order = FIRST
  []
[]

[Functions]
  [exact_x]
    type = ParsedFunction
    expression = 'sin(pi * x) * sin(pi * y)'
  []
  [exact_y]
    type = ParsedFunction
    expression = 'x * x - y * y'
  []
  [force_x]
    type = ParsedFunction
    expression = '2 * pi * pi * sin(pi * x) * sin(pi * y)'
  []
[]

[Kernels]
  [diff_v]
    type = ADVectorDiffusion
    variable = v
  []
  [force_v]
    type = VectorBodyForce
    variable = v
    function_x = force_x
    function_y = 0
  []
  [diff_ux]
    type = ADDiffusion
    variable = ux
  []
  [force_ux]
    type = BodyForce
    variable = ux
    function = force_x
  []
  [diff_uy]
    type = ADDiffusion
    variable = uy
  []
[]

[DGKernels]
  [dg_v]
    type = ADVectorDGDiffusion
    variable = v
    sigma = 6
    epsilon = -1
  []
  [dg_ux]
    type = ADDGDiffusion
    variable = ux
    sigma = 6
    epsilon = -1
  []
  [dg_uy]
    type = ADDGDiffusion
    variable = uy
    sigma = 6
    epsilon = -1
  []
[]

[BCs]
  [v]
    type = VectorPenaltyDirichletBC
    variable = v
    boundary = 'left right top bottom'
    penalty = 1e4
    x_exact_sln = exact_x
    y_exact_sln = exact_y
  []
  [ux]
    type = FunctionPenaltyDirichletBC
    variable = ux
    boundary = 'left right top bottom'
    penalty = 1e4
    function = exact_x
  []
  [uy]
    type = FunctionPenaltyDirichletBC
    variable = uy
    boundary = 'left right top bottom'
    penalty = 1e4
    function = exact_y
  []
[]

[AuxVariables]
  [vx]
    family = MONOMIAL
    order = FIRST
  []
  [vy]
    family = MONOMIAL
    order = FIRST
  []
[]

[AuxKernels]
  [vx]
    type = VectorVariableComponentAux
    variable = vx
    vector_variable = v
    component = x
  []
  [vy]
    type = VectorVariableComponentAux
    variable = vy
    vector_variable = v
    component = y
  []
[]

[Postprocessors]
  # the vector components against the scalar solutions (zero up to round-off)
  [difference_x]
    type = ElementL2Difference
    variable = vx
    other_variable = ux
  []
  [difference_y]
    type = ElementL2Difference
    variable = vy
    other_variable = uy
  []
  # the vector solution against the exact solution
  [error_x]
    type = ElementL2Error
    variable = vx
    function = exact_x
  []
  [error_y]
    type = ElementL2Error
    variable = vy
    function = exact_y
  []
[]

[Executioner]
  type = Steady
  solve_type = NEWTON
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
  nl_rel_tol = 1e-12
[]

[Outputs]
  exodus = true
  csv = true
[]
