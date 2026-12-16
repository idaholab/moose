##########################################################
# Conservation of mixture enthalpy in a closed, quiescent cavity whose dispersed phase density
# triples in time. With no boundary flux and no source, the integral of rho_m cp_m T is invariant.
# The conservative time derivative ('conservative_form', written out below because it is under
# test) keeps it to round-off; the non-conservative form would let it rise about threefold.
# The phase fraction is a fixed auxiliary field, so that rho_m cp_m depends on time alone, and the
# relative linear tolerances are tightened so the iteration error stays below that round-off.
# Adapted from energy-slip-wall-conservation.i.
##########################################################

mu = 1.0
rho = 1e3
mu_d = 0.3
# Prescribed in time, and comparable to the continuous phase density so that the term under test
# is a leading contribution
rho_d = 500.0
rho_d_final_factor = 3.0
t_end = 0.2   # matches num_steps * dt in the Executioner below
dp = 0.01
slip = 0.0    # no drift flux: this case tests the transient alone
T_initial = 300

# Currently required by the mixture Physics
k = 1
k_d = 1
cp = 1
# Different from cp, so that the enthalpy drift flux does not vanish identically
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
  linear_sys_names = 'u_system v_system pressure_system energy_system'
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
        system_names = 'energy_system'
        phase_1_fraction_name = 'phase_1'
        phase_2_fraction_name = 'phase_2'

        # The phase fraction is a fixed auxiliary field, see the header
        add_phase_transport_equation = false

        phase_1_density_name = ${rho}
        phase_1_viscosity_name = ${mu}
        phase_1_specific_heat_name = ${cp}
        phase_1_thermal_conductivity_name = ${k}

        phase_2_density_name = 'rho_d_t'
        phase_2_density_time_derivative = 'drho_d_dt'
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
  [T_fluid]
    type = MooseLinearVariableFVReal
    solver_sys = energy_system
    initial_condition = ${T_initial}
  []
[]

[AuxVariables]
  [phase_2]
    type = MooseLinearVariableFVReal
    [AuxKernel]
      type = FunctionAux
      function = stratified
      execute_on = 'INITIAL'
    []
  []
[]

[Functions]
  [stratified]
    # Non-uniform, so that the coefficient of the enthalpy drift flux varies in space
    type = ParsedFunction
    expression = 'if(y > 0.05, 0.7, 0.3)'
  []
[]

[FunctorMaterials]
  # The factor in the energy time derivative, and the integrand of the conserved quantity. The
  # mixture specific heat created by the Physics is the mass-weighted average, so this product is
  # the mixture enthalpy density per unit temperature.
  [rho_cp]
    type = ParsedFunctorMaterial
    property_name = 'rho_cp'
    expression = 'rho_mixture * cp_mixture'
    functor_names = 'rho_mixture cp_mixture'
  []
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
  # d(rho_m cp_m)/dt. The phase fraction is a fixed auxiliary field, so alpha_dot is zero, and the
  # continuous phase density is constant, so only the dispersed phase contributes:
  #   d(rho_m cp_m)/dt = cp_d alpha d(rho_d)/dt .
  [drho_cp_dt]
    type = ParsedFunctorMaterial
    property_name = 'drho_cp_dt'
    expression = '${cp_d} * phase_2 * drho_d_dt'
    functor_names = 'phase_2 drho_d_dt'
  []
  [enthalpy_density]
    type = ParsedFunctorMaterial
    property_name = 'enthalpy_density'
    expression = 'rho_cp * T_fluid'
    functor_names = 'rho_cp T_fluid'
  []
[]

# The energy equation, written out so that the slip velocity is a prescribed uniform constant and
# so that no conduction kernel is present. The only terms able to reach a wall are the two
# advective ones.
[LinearFVKernels]
  [T_time]
    type = LinearFVTimeDerivative
    variable = T_fluid
    factor = 'rho_cp'
    conservative_form = true
  []
  [T_advection]
    type = LinearFVEnergyAdvection
    variable = T_fluid
    advected_quantity = 'temperature'
    cp = 'cp_mixture'
    advected_interp_method = upwind
    rhie_chow_user_object = ins_rhie_chow_interpolator
  []
  # The term under test. No 'slip_boundaries' is given, so every boundary is impermeable.
  [T_drift_flux]
    type = LinearWCNSFV2PEnergyDriftFlux
    variable = T_fluid
    advected_interp_method = upwind
    u_slip = 0
    v_slip = ${slip}
    rho_d = ${rho_d}
    rho_c = ${rho}
    cp_d = ${cp_d}
    cp_c = ${cp}
    fraction_dispersed = phase_2
  []
[]

[Executioner]
  type = PIMPLE
  rhie_chow_user_object = 'ins_rhie_chow_interpolator'

  scheme = bdf2
  num_steps = 40
  dt = 0.005

  momentum_systems = 'u_system v_system'
  pressure_system = 'pressure_system'
  energy_system = 'energy_system'
  momentum_equation_relaxation = 0.8
  energy_equation_relaxation = 0.9
  pressure_variable_relaxation = 0.3

  num_iterations = 50
  pressure_absolute_tolerance = 1e-11
  momentum_absolute_tolerance = 1e-11
  energy_absolute_tolerance = 1e-11
  momentum_petsc_options_iname = '-pc_type -pc_hypre_type'
  momentum_petsc_options_value = 'hypre boomeramg'
  pressure_petsc_options_iname = '-pc_type -pc_hypre_type'
  pressure_petsc_options_value = 'hypre boomeramg'
  energy_petsc_options_iname = '-pc_type -pc_factor_shift_type'
  energy_petsc_options_value = 'lu NONZERO'
  momentum_l_abs_tol = 1e-13
  pressure_l_abs_tol = 1e-13
  energy_l_abs_tol = 1e-13
  # The default relative linear tolerance of 1e-5 binds before the absolute ones and leaves an
  # iteration error larger than the round-off this case checks
  momentum_l_tol = 1e-12
  pressure_l_tol = 1e-12
  energy_l_tol = 1e-12
  continue_on_max_its = true

  pin_pressure = true
  pressure_pin_value = 0.0
  pressure_pin_point = '0.0 0.0 0.0'
[]

[Postprocessors]
  [enthalpy_integral]
    type = ElementIntegralFunctorPostprocessor
    functor = 'enthalpy_density'
    execute_on = 'INITIAL TIMESTEP_END'
  []
  # The assertion: this must stay at zero
  [enthalpy_integral_drift]
    type = ChangeOverTimePostprocessor
    postprocessor = enthalpy_integral
    change_with_respect_to_initial = true
    execute_on = 'INITIAL TIMESTEP_END'
  []
  # The assertion, expressed as a fraction so its meaning does not depend on the domain size
  [enthalpy_relative_drift]
    type = ParsedPostprocessor
    expression = 'enthalpy_integral_drift / 9000.0'
    pp_names = 'enthalpy_integral_drift'
  []
  [max_T]
    type = ElementExtremeValue
    variable = T_fluid
  []
  [min_T]
    type = ElementExtremeValue
    variable = T_fluid
    value_type = min
  []
[]

[Outputs]
  csv = true
[]
