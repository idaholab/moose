# Common part of the interfacial mass transfer verifications. Not run on its own.
#
# A closed, uniform, quiescent box in which the transfer generates the dispersed phase and absorbs
# its latent heat from the energy equation. Every field stays uniform, so each including input
# reduces to ODEs with an exact answer. The including input sets 'gamma_name' to the functor
# carrying the transfer rate.
#
# Continuous phase, liquid
rho = 1000.0
mu = 1e-3
cp = 4000.0
k = 0.6

# Dispersed phase. Equal densities keep the mixture density, and so the mass and volume of the
# closed box, constant. Equal specific heats leave the latent heat as the only term driving the
# energy equation.
rho_d = 1000.0
mu_d = 1e-5
cp_d = 4000.0
k_d = 0.03

# Latent heat, far smaller than a real one so that the phase fraction changes by a large factor
# within a few steps
h_fg = 1e4

# Initial state. The superheat drives the transfer.
T_initial = 375.0
alpha_initial = 0.05
area_initial = 300.0

t_end = 2.0

[Mesh]
  [gen]
    type = GeneratedMeshGenerator
    dim = 2
    xmin = 0
    xmax = 0.1
    ymin = 0
    ymax = 0.1
    nx = 4
    ny = 4
  []
[]

[Problem]
  linear_sys_names = 'u_system v_system pressure_system phase_system energy_system xi_system'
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
    [FluidHeatTransferSegregated]
      [energy]
        system_names = 'energy_system'
        thermal_conductivity = 'k_mixture'
        specific_heat = 'cp_mixture'
        initial_temperature = ${T_initial}

        energy_wall_boundaries = 'top left right bottom'
        energy_wall_types = 'heatflux heatflux heatflux heatflux'
        energy_wall_functors = '0 0 0 0'
      []
    []
    [TwoPhaseMixtureSegregated]
      [mixture]
        system_names = 'phase_system'
        fluid_heat_transfer_physics = 'energy'

        phase_1_fraction_name = 'phase_1'
        phase_2_fraction_name = 'phase_2'
        initial_phase_fraction = ${alpha_initial}

        phase_1_density_name = ${rho}
        phase_1_viscosity_name = ${mu}
        phase_1_specific_heat_name = ${cp}
        phase_1_thermal_conductivity_name = ${k}

        phase_2_density_name = ${rho_d}
        phase_2_viscosity_name = ${mu_d}
        phase_2_specific_heat_name = ${cp_d}
        phase_2_thermal_conductivity_name = ${k_d}

        use_dispersed_phase_drag_model = true
        particle_diameter = 1e-3
      []
    []
  []
[]

[FunctorMaterials]
  # The factor the energy time derivative is built on. The mixture specific heat the Physics
  # creates is the mass-weighted average, so this product is the mixture enthalpy density per unit
  # temperature.
  [rho_cp]
    type = ParsedFunctorMaterial
    property_name = 'rho_cp'
    expression = 'rho_mixture * cp_mixture'
    functor_names = 'rho_mixture cp_mixture'
  []
[]

[Variables]
  [interface_area]
    type = MooseLinearVariableFVReal
    solver_sys = xi_system
    initial_condition = ${area_initial}
  []
[]

# The interfacial area transport equation, written out here because no Physics assembles it. With
# no flow the advection contributes nothing, so the transient balances the sources.
[LinearFVKernels]
  [area_time]
    type = LinearFVTimeDerivative
    variable = interface_area
    factor = ${rho_d}
    conservative_form = true
  []
  [area_sources]
    type = LinearWCNSFV2PInterfaceAreaSourceSink
    variable = interface_area
    model = 'hibiki-ishii'

    u_d = vel_x
    v_d = vel_y

    rho_d = ${rho_d}
    rho_c = ${rho}
    fraction_dispersed = 'phase_2'
    sigma = 0.059
    epsilon = 1e-6

    # The one rate the phase equation is driven by, named by the input that includes this file
    mass_transfer_rate = ${gamma_name}

    # Zeroing both interaction coefficients leaves the phase change term as the only source, which
    # is what the invariant in the header was derived for. Hibiki and Ishii has no wake
    # entrainment, so this switches off every bubble interaction.
    gamma_c = 0
    gamma_b = 0
  []
[]

[LinearFVBCs]
[]

[Executioner]
  type = PIMPLE
  rhie_chow_user_object = 'ins_rhie_chow_interpolator'

  dt = 0.2
  end_time = ${t_end}

  momentum_systems = 'u_system v_system'
  pressure_system = 'pressure_system'
  energy_system = 'energy_system'
  active_scalar_systems = 'phase_system xi_system'

  momentum_equation_relaxation = 0.8
  pressure_variable_relaxation = 0.3
  energy_equation_relaxation = 0.9
  active_scalar_equation_relaxation = '0.9 0.9'

  num_iterations = 200
  pressure_absolute_tolerance = 1e-11
  momentum_absolute_tolerance = 1e-11
  energy_absolute_tolerance = 1e-11
  active_scalar_absolute_tolerance = 1e-11

  momentum_l_abs_tol = 1e-13
  pressure_l_abs_tol = 1e-13
  energy_l_abs_tol = 1e-13
  active_scalar_l_abs_tol = 1e-13
  momentum_l_tol = 1e-12
  pressure_l_tol = 1e-12
  energy_l_tol = 1e-12
  active_scalar_l_tol = 1e-12
  continue_on_max_its = true

  pin_pressure = true
  pressure_pin_value = 0.0
  pressure_pin_point = '0.0 0.0 0.0'

  print_fields = false
[]

[Postprocessors]
  [alpha]
    type = ElementAverageValue
    variable = phase_2
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [area]
    type = ElementAverageValue
    variable = interface_area
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [temperature]
    type = ElementAverageValue
    variable = T_fluid
    execute_on = 'INITIAL TIMESTEP_END'
  []
  # chi / alpha^(2/3), constant under the phase change term alone. See the header.
  [number_invariant]
    type = ParsedPostprocessor
    expression = 'area / alpha^(2.0/3.0)'
    pp_names = 'area alpha'
    execute_on = 'INITIAL TIMESTEP_END'
  []
[]

[Outputs]
  csv = true
[]
