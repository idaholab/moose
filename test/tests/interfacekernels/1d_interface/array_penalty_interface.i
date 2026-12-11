# Couples a two-component array variable u on block 0 to the two standard variables v0 and v1 on
# block 1, which are stacked into the neighbor components. The coupling matrix couples the standard
# variables with each other. The penalty is scaled by the standard variable w on block 0 and by the
# three-component array variable z on block 1, which are not coupled through the interface. The
# array variables use AD kernels and boundary conditions, which support computing the residual and
# Jacobian together.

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
    type = ADArrayDiffusion
    variable = u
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
    type = ADArrayDiffusion
    variable = z
    block = '1'
  []
  [reaction_z]
    type = ADArrayReaction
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
    type = ADArrayDirichletBC
    variable = u
    boundary = 'left'
    values = '1 2'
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
    type = ADArrayDirichletBC
    variable = z
    boundary = 'right'
    values = '0.1 0.2 0.3'
  []
[]

[Materials]
  [R]
    type = ADGenericConstantMaterial
    prop_names = R
    prop_values = 2
  []
[]

[Preconditioning]
  [smp]
    type = SMP
    full = true
  []
[]

[Executioner]
  type = Steady
  solve_type = NEWTON
  nl_rel_tol = 1e-12
[]
