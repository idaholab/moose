# Couples array variables with different numbers of components across an interface through
# ArrayPenaltyInterface with a rectangular coupling matrix. By default the three-component
# variable a on block 0 is coupled to the two-component variable b on block 1. The two-component
# variable c on block 0 and the three-component variable d on block 1 are used to test the
# opposite case.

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
  [a]
    block = '0'
    components = 3
  []
  [b]
    block = '1'
    components = 2
  []
  [c]
    block = '0'
    components = 2
  []
  [d]
    block = '1'
    components = 3
  []
[]

[Kernels]
  [diff_a]
    type = ArrayDiffusion
    variable = a
    block = '0'
    diffusion_coefficient = D3
  []
  [diff_b]
    type = ArrayDiffusion
    variable = b
    block = '1'
    diffusion_coefficient = D2
  []
  [diff_c]
    type = ArrayDiffusion
    variable = c
    block = '0'
    diffusion_coefficient = D2
  []
  [diff_d]
    type = ArrayDiffusion
    variable = d
    block = '1'
    diffusion_coefficient = D3
  []
[]

[InterfaceKernels]
  [interface]
    type = ArrayPenaltyInterface
    variable = a
    neighbor_var = b
    boundary = 'primary0_interface'
    penalty = 3
    coupling_matrix = '1 0.5; -0.2 2; 0.3 -1'
  []
[]

[BCs]
  [left_a]
    type = ArrayDirichletBC
    variable = a
    boundary = 'left'
    values = '1 2 3'
  []
  [right_b]
    type = ArrayDirichletBC
    variable = b
    boundary = 'right'
    values = '0 0.5'
  []
  [left_c]
    type = ArrayDirichletBC
    variable = c
    boundary = 'left'
    values = '1 2'
  []
  [right_d]
    type = ArrayDirichletBC
    variable = d
    boundary = 'right'
    values = '0 0.5 1'
  []
[]

[Materials]
  [D2]
    type = GenericConstantArray
    prop_name = D2
    prop_value = '4 2'
  []
  [D3]
    type = GenericConstantArray
    prop_name = D3
    prop_value = '4 2 1'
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
