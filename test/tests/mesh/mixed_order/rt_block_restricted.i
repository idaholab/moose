# A block-restricted RAVIART_THOMAS variable on a QUAD9 block next to a LAGRANGE variable on a QUAD4
# block. The RT basis is not defined on QUAD4, so assembly must skip it on the QUAD4 block. The RT
# block solves the 2D grad-div problem of test/tests/kernels/vector_fe/grad_div.i, and its error
# matches the error of that problem on the QUAD9 block alone.

a = 1
b = 1
k = acos(-1)

[Mesh]
  [rt_block]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 8
    ny = 8
    xmin = -1
    xmax = 1
    ymin = -1
    ymax = 1
    elem_type = QUAD9
    subdomain_ids = 0
    boundary_name_prefix = rt
  []
  [lagrange_block]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 4
    ny = 4
    xmin = 2
    xmax = 4
    ymin = -1
    ymax = 1
    elem_type = QUAD4
    subdomain_ids = 1
    boundary_name_prefix = lagrange
    boundary_id_offset = 10
  []
  [combine]
    type = CombinerGenerator
    inputs = 'rt_block lagrange_block'
  []
[]

[Variables]
  [u]
    family = RAVIART_THOMAS
    order = FIRST
    block = 0
  []
  [T]
    family = LAGRANGE
    order = FIRST
    block = 1
  []
[]

[Functions]
  [F]
    type = ParsedVectorFunction
    expression_x = cos(${k}*x)*sin(${k}*y)
    expression_y = cos(${k}*y)*sin(${k}*x)
    div = -2*${k}*sin(${k}*x)*sin(${k}*y)
  []
  [f]
    type = ParsedVectorFunction
    expression_x = (2*${a}*${k}^2+${b})*cos(${k}*x)*sin(${k}*y)
    expression_y = (2*${a}*${k}^2+${b})*cos(${k}*y)*sin(${k}*x)
  []
[]

[Kernels]
  [divergence]
    type = DivDivField
    variable = u
    coeff = ${a}
  []
  [coefficient]
    type = VectorFunctionReaction
    variable = u
    function = ${b}
  []
  [forcing]
    type = VectorBodyForce
    variable = u
    function = f
  []
  [diffusion]
    type = Diffusion
    variable = T
  []
[]

[BCs]
  [rt_sides]
    type = VectorDivPenaltyDirichletBC
    variable = u
    function = F
    penalty = 1e10
    boundary = 'rt_left rt_right rt_top rt_bottom'
  []
  [T_left]
    type = DirichletBC
    variable = T
    boundary = lagrange_left
    value = 0
  []
  [T_right]
    type = DirichletBC
    variable = T
    boundary = lagrange_right
    value = 1
  []
  [T_flux]
    type = NeumannBC
    variable = T
    boundary = lagrange_top
    value = 1
  []
[]

[Postprocessors]
  [L2Error]
    type = ElementVectorL2Error
    variable = u
    function = F
    block = 0
  []
[]

[Executioner]
  type = Steady
  solve_type = NEWTON
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
[]

[Outputs]
  csv = true
[]
