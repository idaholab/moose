# Couples a three-component array variable u to itself across an interface inside its domain, so
# that the primary and the secondary variables are the same variable. The coupling matrix couples
# the components across the interface.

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
    components = 3
  []
[]

[Kernels]
  [diff]
    type = ArrayDiffusion
    variable = u
    diffusion_coefficient = D
  []
[]

[InterfaceKernels]
  [interface]
    type = ArrayPenaltyInterface
    variable = u
    neighbor_var = u
    boundary = 'primary0_interface'
    penalty = 3
    coupling_matrix = '1 0.2 0; -0.1 2 0.3; 0 0.4 1'
  []
[]

[BCs]
  [left]
    type = ArrayDirichletBC
    variable = u
    boundary = 'left'
    values = '1 2 3'
  []
  [right]
    type = ArrayDirichletBC
    variable = u
    boundary = 'right'
    values = '0 0.5 1'
  []
[]

[Materials]
  [D]
    type = GenericConstantArray
    prop_name = D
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
