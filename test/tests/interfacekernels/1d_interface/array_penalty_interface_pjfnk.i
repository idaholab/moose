# Same problem as array_penalty_interface.i, solved with PJFNK and the default preconditioning
# matrix, which only couples each variable to itself, so that the Jacobian of the interface kernel
# is assembled through computeJacobian. AD objects would switch the matrix coupling to full, so only
# non-AD objects are used, and the Dirichlet conditions of the array variables are imposed by
# penalty.

[Mesh]
  [gen]
    type = GeneratedMeshGenerator
    dim = 1
    nx = 10
    xmax = 2
  []
  [subdomain1]
    input = gen
    type = SubdomainBoundingBoxGenerator
    bottom_left = '1.0 0 0'
    block_id = 1
    top_right = '2.0 1.0 0'
  []
  [interface]
    type = SideSetsBetweenSubdomainsGenerator
    input = 'subdomain1'
    primary_block = '0'
    paired_block = '1'
    new_boundary = 'primary0_interface'
  []
[]

[Variables]
  [u]
    block = '0'
    components = 2
  []
  [v0]
    block = '1'
  []
  [v1]
    block = '1'
  []
  [w]
    block = '0'
  []
  [z]
    block = '1'
    components = 3
  []
[]

[Kernels]
  [diff_u]
    type = ArrayDiffusion
    variable = u
    diffusion_coefficient = D2
    block = '0'
  []
  [diff_v0]
    type = Diffusion
    variable = v0
    block = '1'
  []
  [diff_v1]
    type = Diffusion
    variable = v1
    block = '1'
  []
  [diff_w]
    type = Diffusion
    variable = w
    block = '0'
  []
  [source_w]
    type = BodyForce
    variable = w
    block = '0'
  []
  [diff_z]
    type = ArrayDiffusion
    variable = z
    diffusion_coefficient = D3
    block = '1'
  []
  [reaction_z]
    type = ArrayReaction
    variable = z
    block = '1'
    reaction_coefficient = R
  []
[]

[InterfaceKernels]
  [interface]
    type = ArrayToStandardPenaltyInterface
    variable = u
    neighbor_var = 'v0 v1'
    boundary = 'primary0_interface'
    penalty = 3
    coupling_matrix = '1 -0.2; 0.5 2'
    primary_coupled_var = w
    secondary_coupled_var = z
  []
[]

[BCs]
  [left]
    type = ArrayPenaltyDirichletBC
    variable = u
    boundary = 'left'
    value = '1 2'
    penalty = 1e6
  []
  [right_v0]
    type = DirichletBC
    variable = v0
    boundary = 'right'
    value = 0
  []
  [right_v1]
    type = DirichletBC
    variable = v1
    boundary = 'right'
    value = 0.5
  []
  [left_w]
    type = DirichletBC
    variable = w
    boundary = 'left'
    value = 0.5
  []
  [right_z]
    type = ArrayPenaltyDirichletBC
    variable = z
    boundary = 'right'
    value = '0.1 0.2 0.3'
    penalty = 1e6
  []
[]

[Materials]
  [D2]
    type = GenericConstantArray
    prop_name = D2
    prop_value = '1 1'
  []
  [D3]
    type = GenericConstantArray
    prop_name = D3
    prop_value = '1 1 1'
  []
  [R]
    type = GenericConstantMaterial
    prop_names = R
    prop_values = 2
  []
[]

[Executioner]
  type = Steady
  nl_rel_tol = 1e-12
[]

[Postprocessors]
  [u0_integral]
    type = ElementIntegralArrayVariablePostprocessor
    variable = u
    component = 0
    block = '0'
  []
  [u1_integral]
    type = ElementIntegralArrayVariablePostprocessor
    variable = u
    component = 1
    block = '0'
  []
  [v0_integral]
    type = ElementIntegralVariablePostprocessor
    variable = v0
    block = '1'
  []
  [v1_integral]
    type = ElementIntegralVariablePostprocessor
    variable = v1
    block = '1'
  []
[]

[Outputs]
  csv = true
[]
