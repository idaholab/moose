# Couples a two-component array variable u on block 0 to the standard variables v0 and v1 on
# block 1, which belong to another nonlinear system. Variable numbers are local to a system, so
# u and v0 have the same number, which must not make the kernel treat u as a neighbor variable.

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
    input = subdomain1
    type = SideSetsBetweenSubdomainsGenerator
    primary_block = '0'
    paired_block = '1'
    new_boundary = 'primary0_interface'
  []
[]
[Problem]
  nl_sys_names = 'u_sys v_sys'
  error_on_jacobian_nonzero_reallocation = true
[]
[Variables]
  [u]
    solver_sys = 'u_sys'
    block = '0'
    components = 2
  []
  [v0]
    solver_sys = 'v_sys'
    block = '1'
  []
  [v1]
    solver_sys = 'v_sys'
    block = '1'
  []
[]
[Kernels]
  [diff_u]
    type = ArrayDiffusion
    variable = u
    block = '0'
    diffusion_coefficient = D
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
[]
[InterfaceKernels]
  [interface_u]
    type = ArrayToStandardPenaltyInterface
    variable = u
    neighbor_var = 'v0 v1'
    boundary = 'primary0_interface'
    penalty = 3
    coupling_matrix = '1 -0.2; 0.5 2'
  []
[]
[BCs]
  [left]
    type = ArrayDirichletBC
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
[]
[Materials]
  [D]
    type = GenericConstantArray
    prop_name = D
    prop_value = '4 2'
  []
[]
[Preconditioning]
  [u]
    type = SMP
    nl_sys = u_sys
    petsc_options_iname = '-pc_type'
    petsc_options_value = 'lu'
  []
  [v]
    type = SMP
    nl_sys = v_sys
    petsc_options_iname = '-pc_type'
    petsc_options_value = 'lu'
  []
[]
[Executioner]
  type = Steady
  solve_type = NEWTON
  nl_abs_tol = 1e-10
[]
