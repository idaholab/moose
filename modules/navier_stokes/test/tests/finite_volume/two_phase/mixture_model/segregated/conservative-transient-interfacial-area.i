##########################################################
# Conservation of interfacial area in a closed, quiescent cavity whose dispersed phase density
# triples in time. With no advection and no source, the integral of rho_d xi is invariant. The
# conservative time derivative ('conservative_form', written out below because it is under test)
# keeps it to round-off; the non-conservative form would let it triple.
# The phase fraction is a fixed auxiliary field, so that rho_d depends on time alone, and the
# relative linear tolerances are tightened as in conservative-transient-energy.i.
##########################################################

dp = 0.01     # particle diameter, required by the mixture Physics but not exercised here
mu = 1.0
rho = 1e3
mu_d = 0.3
# Prescribed in time
rho_d = 500.0
rho_d_final_factor = 3.0
t_end = 0.2   # matches num_steps * dt in the Executioner below
T_initial = 300

# Currently required by the mixture Physics
k = 1
k_d = 1
cp = 1
cp_d = 10

[Mesh]
  [gen]
    type = GeneratedMeshGenerator
    dim = 2
    xmin = 0
    xmax = 0.1
    ymin = 0
    ymax = 0.1
    nx = 8
    ny = 8
  []
[]

[Problem]
  linear_sys_names = 'u_system v_system pressure_system xi_system'
[]

[Physics]
  [NavierStokes]
    [FlowSegregated]
      [flow]
        compressibility = 'weakly-compressible'
        density = 'rho_mixture'
        dynamic_viscosity = 'mu_mixture'

        initial_velocity = '1e-12 1e-12 0'
        initial_pressure = 0

        wall_boundaries = 'top left right bottom'
        momentum_wall_types = 'noslip noslip noslip noslip'
        momentum_wall_functors = '0 0; 0 0; 0 0; 0 0'

        orthogonality_correction = false
        pressure_two_term_bc_expansion = true
        momentum_advection_interpolation = 'upwind'
      []
    []
    [TwoPhaseMixtureSegregated]
      [mixture]
        system_names = 'xi_system'
        phase_1_fraction_name = 'phase_1'
        phase_2_fraction_name = 'phase_2'

        # The phase fraction is a fixed auxiliary field, see the header
        add_phase_transport_equation = false

        phase_1_density_name = ${rho}
        phase_1_viscosity_name = ${mu}
        phase_1_specific_heat_name = ${cp}
        phase_1_thermal_conductivity_name = ${k}

        phase_2_density_name = 'rho_d_t'
        phase_2_viscosity_name = ${mu_d}
        phase_2_specific_heat_name = ${cp_d}
        phase_2_thermal_conductivity_name = ${k_d}

        use_dispersed_phase_drag_model = true
        particle_diameter = ${dp}
      []
    []
  []
[]

[Variables]
  [interface_area]
    type = MooseLinearVariableFVReal
    solver_sys = xi_system
    initial_condition = ${T_initial}
  []
[]

[AuxVariables]
  [phase_2]
    type = MooseLinearVariableFVReal
    [AuxKernel]
      type = FunctionAux
      function = uniform_alpha
      execute_on = 'INITIAL'
    []
  []
[]

[Functions]
  [uniform_alpha]
    # Uniform, so that rho_m has no spatial gradient and a uniform velocity stays uniform
    type = ParsedFunction
    expression = '0.5'
  []
[]

[FunctorMaterials]
  # The factor in the energy time derivative, and the integrand of the conserved quantity. The
  # mixture specific heat created by the Physics is the mass-weighted average, so this product is
  # rho_d(t) = rho_d0 (1 + (f - 1) t / t_end), so d(rho_d)/dt = rho_d0 (f - 1) / t_end
  [rho_d_t]
    type = ParsedFunctorMaterial
    property_name = 'rho_d_t'
    expression = '${rho_d} * (1 + (${rho_d_final_factor} - 1) * t / ${t_end})'
  []
  [drho_d_dt]
    type = ParsedFunctorMaterial
    property_name = 'drho_d_dt'
    expression = '${rho_d} * (${rho_d_final_factor} - 1) / ${t_end}'
  []
  # The conserved density
  [area_density]
    type = ParsedFunctorMaterial
    property_name = 'area_density'
    expression = 'rho_d_t * interface_area'
    functor_names = 'rho_d_t interface_area'
  []
[]

# The interfacial area equation, written out with no advection so that the transient is the only
# term. The momentum equation is built by the Physics above, which assembles the same conservative
# form because that is what the time derivative kernel does by default.
[LinearFVKernels]
  # Activated by the interface_area_expansion test only
  inactive = 'xi_sources'
  # The interfacial area transport without its sources
  [xi_time]
    type = LinearFVTimeDerivative
    variable = interface_area
    factor = 'rho_d_t'
    conservative_form = true
  []
  # The area sources with no coalescence, breakage or phase change, so that only the expansion
  # term (1/3) xi d(rho_d)/dt remains
  [xi_sources]
    type = LinearWCNSFV2PInterfaceAreaSourceSink
    variable = interface_area
    u_d = 0
    v_d = 0
    rho_d = rho_d_t
    rho_d_dot = drho_d_dt
    rho_c = ${rho}
    epsilon = 0
    fraction_dispersed = phase_2
  []
[]

[LinearFVBCs]
[]

[Executioner]
  type = PIMPLE
  rhie_chow_user_object = 'ins_rhie_chow_interpolator'

  # BDF2 explicitly, not the default. The default is implicit Euler, and the rate at which the
  # residual drift below vanishes is the rate of the integrator, so leaving it unset would halve
  # the order and hide what this case is measuring.
  scheme = bdf2
  num_steps = 40
  dt = 0.005

  momentum_systems = 'u_system v_system'
  pressure_system = 'pressure_system'
  turbulence_systems = ''
  active_scalar_systems = 'xi_system'
  momentum_equation_relaxation = 0.8
  active_scalar_equation_relaxation = 0.9
  pressure_variable_relaxation = 0.3

  num_iterations = 50
  pressure_absolute_tolerance = 1e-11
  momentum_absolute_tolerance = 1e-11
  active_scalar_absolute_tolerance = 1e-11
  momentum_petsc_options_iname = '-pc_type -pc_hypre_type'
  momentum_petsc_options_value = 'hypre boomeramg'
  pressure_petsc_options_iname = '-pc_type -pc_hypre_type'
  pressure_petsc_options_value = 'hypre boomeramg'
  active_scalar_petsc_options_iname = '-pc_type -pc_factor_shift_type'
  active_scalar_petsc_options_value = 'lu NONZERO'
  momentum_l_abs_tol = 1e-13
  pressure_l_abs_tol = 1e-13
  active_scalar_l_abs_tol = 1e-13
  momentum_l_tol = 1e-12
  pressure_l_tol = 1e-12
  active_scalar_l_tol = 1e-12
  continue_on_max_its = true

  pin_pressure = true
  pressure_pin_value = 0.0
  pressure_pin_point = '0.0 0.0 0.0'
[]

[Postprocessors]
  # Activated with the expansion term only
  inactive = 'xi_expansion_error'
  # Interfacial area: the integral of rho_d xi must not move either
  [area_integral]
    type = ElementIntegralFunctorPostprocessor
    functor = 'area_density'
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [area_drift]
    type = ChangeOverTimePostprocessor
    postprocessor = area_integral
    change_with_respect_to_initial = true
    execute_on = 'INITIAL TIMESTEP_END'
  []
  # Reported so that a failure is legible: without the terms neither of these moves at all
  [xi_average]
    type = ElementAverageValue
    variable = interface_area
  []
  # With the expansion term, d(rho_d xi)/dt = (1/3) xi d(rho_d)/dt gives
  # xi = xi_0 (rho_d / rho_d0)^(-2/3)
  [xi_expansion_error]
    type = ParsedPostprocessor
    expression = 'abs(xi_average / (${T_initial} * (1 + (${rho_d_final_factor} - 1) * t / ${t_end})^(-2/3)) - 1)'
    pp_names = 'xi_average'
    use_t = true
  []
[]

[Outputs]
  csv = true
[]
