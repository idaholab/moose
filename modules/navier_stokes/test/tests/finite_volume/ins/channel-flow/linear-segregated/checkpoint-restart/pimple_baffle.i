# Transient porous channel flow through two pressure baffles. Recovering it from a checkpoint relies
# on the relaxed baffle pressure jumps, the reconstructed and jump-aware gradients and the Rhie-Chow
# H/A and 1/A fields carried over from the checkpointed time step.

mu = 2e-3
rho = 1000
u_in = 2

[Mesh]
  # Keep the element ids, which order the sampled cell values, independent of the partitioning
  allow_renumbering = false
  [mesh]
    type = CartesianMeshGenerator
    dim = 2
    dx = '0.5 0.5 0.5'
    dy = '0.5'
    ix = '5 5 5'
    iy = '3'
    subdomain_id = '1 2 3'
  []
  [baffle]
    type = SideSetsBetweenSubdomainsGenerator
    input = mesh
    primary_block = '1'
    paired_block = '2'
    new_boundary = 'baffle'
  []
  [baffle2]
    type = SideSetsBetweenSubdomainsGenerator
    input = baffle
    primary_block = '2'
    paired_block = '3'
    new_boundary = 'baffle2'
  []
  # Shearing the mesh makes the nonorthogonal correction use the pressure gradient, which on the
  # baffles depends on the H/A and 1/A fields of the previous momentum predictor.
  [shear]
    type = ParsedNodeTransformGenerator
    input = baffle2
    x_function = 'x + 0.2 * y'
    y_function = 'y'
    z_function = 'z'
  []
[]

[Problem]
  linear_sys_names = 'u_system v_system pressure_system'
  previous_nl_solution_required = true
[]

[Physics]
  [NavierStokes]
    [FlowSegregated]
      [flow]
        velocity_variable = 'superficial_u superficial_v'
        pressure_variable = 'pressure'

        density = ${rho}
        dynamic_viscosity = ${mu}

        porous_medium_treatment = true
        porosity = porosity
        porosity_interface_pressure_treatment = bernoulli
        pressure_drop_sidesets = 'baffle baffle2'
        pressure_drop_form_factors = '0.5 0.5'
        pressure_jump_relaxation = 0.1
        pressure_gradient_relaxation = 1.0

        friction_blocks = '2'
        friction_types = 'Forchheimer'
        friction_coeffs = 'forch'

        inlet_boundaries = 'left'
        momentum_inlet_types = 'fixed-velocity'
        momentum_inlet_functors = '${u_in} 0'
        outlet_boundaries = 'right'
        momentum_outlet_types = 'fixed-pressure'
        pressure_functors = '0'
        wall_boundaries = 'top bottom'
        momentum_wall_types = 'symmetry symmetry'

        momentum_advection_interpolation = 'upwind'
        momentum_two_term_bc_expansion = false
        pressure_two_term_bc_expansion = false
        orthogonality_correction = true
        pressure_projection_method = 'consistent'
        transient = true
      []
    []
  []
[]

[FunctorMaterials]
  [forch]
    type = GenericVectorFunctorMaterial
    prop_names = forch
    prop_values = '10 10 10'
  []
  [porosity]
    type = PiecewiseByBlockFunctorMaterial
    prop_name = porosity
    subdomain_to_prop_value = '1 1.0 2 0.5 3 1.0'
  []
[]

[Executioner]
  type = PIMPLE
  rhie_chow_user_object = pins_rhie_chow_interpolator
  momentum_systems = 'u_system v_system'
  pressure_system = pressure_system
  momentum_equation_relaxation = 0.5
  pressure_variable_relaxation = 0.3
  # Few outer iterations per time step leave each step unconverged, so the result depends on the
  # state carried between time steps.
  num_iterations = 3
  continue_on_max_its = true
  pressure_absolute_tolerance = 1e-14
  momentum_absolute_tolerance = 1e-14
  # Direct solves keep the continuous and recovered runs free of iterative-solver roundoff.
  momentum_petsc_options_iname = '-pc_type'
  momentum_petsc_options_value = 'lu'
  pressure_petsc_options_iname = '-pc_type'
  pressure_petsc_options_value = 'lu'
  print_fields = false
  dt = 0.05
  end_time = 0.4
  num_piso_iterations = 0
[]

# Every cell value at every time step, so a checkpoint recovery mid-transient is compared exactly
[VectorPostprocessors]
  [sample]
    type = ElementValueSampler
    variable = 'superficial_u superficial_v pressure'
    sort_by = id
  []
[]

[Outputs]
  csv = true
  execute_on = 'timestep_end'
[]
