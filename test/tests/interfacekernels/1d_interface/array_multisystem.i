# Two array variables coupled by array interface kernels, each living on its own nonlinear
# system. An array interface kernel must only contribute to the system of its 'variable', never
# to the 'neighbor_var' rows that belong to a different system.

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
  [interface_flipped]
    input = interface
    type = SideSetsBetweenSubdomainsGenerator
    primary_block = '1'
    paired_block = '0'
    new_boundary = 'primary1_interface'
  []
[]

[Problem]
  nl_sys_names = 'u_sys v_sys'
  # Guards against an interface kernel inserting into the wrong system's matrix: the neighbor
  # rows and columns live in a different system and are not part of the current system's
  # sparsity pattern.
  error_on_jacobian_nonzero_reallocation = true
[]

[Variables]
  [u]
    solver_sys = 'u_sys'
    block = '0'
    components = 2
  []
  [v]
    solver_sys = 'v_sys'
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
  # One interface kernel per direction so that both systems receive an interface contribution
  # and both Jacobians are exercised. The matrix reaction rate coefficients couple the components.
  [interface_u]
    type = ArrayInterfaceReaction
    variable = u
    neighbor_var = v
    boundary = 'primary0_interface'
    forward_rate = ku
    backward_rate = kv
  []
  [interface_v]
    type = ArrayInterfaceReaction
    variable = v
    neighbor_var = u
    boundary = 'primary1_interface'
    forward_rate = kv
    backward_rate = ku
  []
[]

[BCs]
  [left]
    type = ArrayDirichletBC
    variable = u
    boundary = 'left'
    values = '1 2'
  []
  [right]
    type = ArrayDirichletBC
    variable = v
    boundary = 'right'
    values = '0 0.5'
  []
[]

[Materials]
  [D]
    type = GenericConstantArray
    prop_name = D
    prop_value = '4 2'
  []
  [ku]
    type = GenericConstant2DArray
    block = '0'
    prop_name = ku
    prop_value = '1 0.5; -0.2 2'
  []
  [kv]
    type = GenericConstant2DArray
    block = '1'
    prop_name = kv
    prop_value = '2 -0.3; 0.4 1'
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
  [res_norm]
    type = Residual
    residual_type = COMPUTE
    execute_on = 'MULTISYSTEM_FIXED_POINT_ITERATION_END'
  []
  # Interface values on both sides, which depend on the coupling between the systems
  [u0_interface]
    type = PointValue
    variable = u0
    point = '1 0 0'
  []
  [u1_interface]
    type = PointValue
    variable = u1
    point = '1 0 0'
  []
  [v0_interface]
    type = PointValue
    variable = v0
    point = '1 0 0'
  []
  [v1_interface]
    type = PointValue
    variable = v1
    point = '1 0 0'
  []
[]

[Convergence]
  [u_conv]
    type = DefaultNonlinearConvergence
    nl_abs_tol = 1e-10
    nl_rel_tol = 1e-10
  []
  [v_conv]
    type = DefaultNonlinearConvergence
    nl_abs_tol = 1e-10
    nl_rel_tol = 1e-10
  []
  # Fixed point (Picard) iterations between the systems converge to the coupled solution
  [fp_conv]
    type = PostprocessorConvergence
    postprocessor = res_norm
    tolerance = 1e-9
    max_iterations = 50
  []
[]

[Executioner]
  type = Steady
  solve_type = 'NEWTON'
  nonlinear_convergence = 'u_conv v_conv'
  multi_system_fixed_point = true
  multi_system_fixed_point_convergence = fp_conv
[]

[Outputs]
  csv = true
  execute_on = 'FINAL'
[]
