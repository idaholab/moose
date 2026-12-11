# Couples a two-component array variable u on block 0 to the two standard variables v0 and v1 on
# block 1, which are stacked into the neighbor components.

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
  active = 'interface'
  [interface]
    type = ArrayPenaltyInterface
    variable = u
    neighbor_var = 'v0 v1'
    boundary = 'primary0_interface'
    penalty = 3
  []
  [reaction]
    type = ArrayInterfaceReaction
    variable = u
    neighbor_var = 'v0 v1'
    boundary = 'primary0_interface'
    forward_rate = kf
    backward_rate = kb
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
  # Reaction rate coefficients for testing ArrayInterfaceReaction with these neighbor variables
  [kf]
    type = GenericConstant2DArray
    block = '0'
    prop_name = kf
    prop_value = '1 0.5; -0.2 2'
  []
  [kb]
    type = GenericConstant2DArray
    block = '1'
    prop_name = kb
    prop_value = '2 -0.3; 0.4 1'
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
