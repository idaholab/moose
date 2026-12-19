# Steady-state test for the ArrayInterfaceReaction kernel.
#
# Specie M transport from domain 1 (0<=x<=1) to domain 2 (1<x<=2) with two components,
# u and v are concentrations in domain 1 and domain 2.
#
# Diffusivities are D1=4 and D2=2 for both components.
# Dirichlet boundary conditions are applied, i.e., u(0)=1, v(2)=0.
#
# At the interface only the reaction R = kf*u - kb*v is applied, which gives
#
#   D1 du/dx = D2 dv/dx = -R
#
# The analytical solutions are
#   component 0 (kf=1, kb=2): u = 1 - x/9, v = -2*(x-2)/9
#   component 1 (kf=2, kb=1): u = 1 - x/4, v = -(x-2)/2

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
    order = FIRST
    family = LAGRANGE
    block = '0'
    components = 2
  []
  [v]
    order = FIRST
    family = LAGRANGE
    block = '1'
    components = 2
  []
[]

[Kernels]
  [diff_u]
    type = ArrayDiffusion
    variable = u
    block = '0'
    diffusion_coefficient = D
  []
  [diff_v]
    type = ArrayDiffusion
    variable = v
    block = '1'
    diffusion_coefficient = D
  []
[]

[InterfaceKernels]
  [interface_reaction]
    type = ArrayInterfaceReaction
    variable = u
    neighbor_var = 'v'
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
    values = '1 1'
  []
  [right]
    type = ArrayDirichletBC
    variable = v
    boundary = 'right'
    values = '0 0'
  []
[]

[Materials]
  active = 'D0 D1 kf kb'
  [D0]
    type = GenericConstantArray
    block = '0'
    prop_name = D
    prop_value = '4 4'
  []
  [D1]
    type = GenericConstantArray
    block = '1'
    prop_name = D
    prop_value = '2 2'
  []
  [kf]
    type = GenericConstantArray
    block = '0'
    prop_name = kf
    prop_value = '1 2'
  []
  [kb]
    type = GenericConstantArray
    block = '1'
    prop_name = kb
    prop_value = '2 1'
  []
  # Alternative coefficient types for the Jacobian tests
  [kf_scalar]
    type = GenericConstantMaterial
    block = '0'
    prop_names = kf
    prop_values = 1
  []
  [kb_scalar]
    type = GenericConstantMaterial
    block = '1'
    prop_names = kb
    prop_values = 2
  []
  [kf_matrix]
    type = GenericConstant2DArray
    block = '0'
    prop_name = kf
    prop_value = '1 0.5; -0.2 2'
  []
  [kb_matrix]
    type = GenericConstant2DArray
    block = '1'
    prop_name = kb
    prop_value = '2 -0.3; 0.4 1'
  []
[]

[AuxVariables]
  [u0]
    block = '0'
  []
  [u1]
    block = '0'
  []
  [v0]
    block = '1'
  []
  [v1]
    block = '1'
  []
[]

[AuxKernels]
  [u0]
    type = ArrayVariableComponent
    variable = u0
    array_variable = u
    component = 0
  []
  [u1]
    type = ArrayVariableComponent
    variable = u1
    array_variable = u
    component = 1
  []
  [v0]
    type = ArrayVariableComponent
    variable = v0
    array_variable = v
    component = 0
  []
  [v1]
    type = ArrayVariableComponent
    variable = v1
    array_variable = v
    component = 1
  []
[]

[Postprocessors]
  [error_u0]
    type = ElementL2Error
    function = '1-x/9'
    variable = u0
    block = '0'
  []
  [error_u1]
    type = ElementL2Error
    function = '1-x/4'
    variable = u1
    block = '0'
  []
  [error_v0]
    type = ElementL2Error
    function = '-2*(x-2)/9'
    variable = v0
    block = '1'
  []
  [error_v1]
    type = ElementL2Error
    function = '-(x-2)/2'
    variable = v1
    block = '1'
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

[Outputs]
  execute_on = 'FINAL'
  csv = true
[]
