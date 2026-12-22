# Sealed, uniformly heated ideal-gas helium, solved with the linear FV PIMPLE solver without a
# pressure pin. The energy equation, rho cp DT/Dt = q, has no pressure work term, so in a rigid
# sealed volume the density stays at rho0 and
#   T(t) = T0 + q t / (rho0 cp),   p(t) = rho0 R T(t).
# Only the mass time derivative, implicit in the pressure through d(rho)/dp, sets the pressure
# level: the pressure equation has no pressure boundary.

p0 = 7e6
T0 = 500
molar_mass = 4.0026e-3
gamma = 1.66667
R_specific = '${fparse 8.3144598 / molar_mass}'
cp = '${fparse gamma * R_specific / (gamma - 1)}'
rho0 = '${fparse p0 / (R_specific * T0)}'
# Heating of 20 K/s
q = '${fparse 20 * rho0 * cp}'

[Mesh]
  [gen]
    type = GeneratedMeshGenerator
    dim = 1
    xmin = 0
    xmax = 1
    nx = 10
  []
[]

[Problem]
  linear_sys_names = 'u_system pressure_system energy_system'
[]

[FluidProperties]
  [helium]
    type = IdealGasFluidProperties
    molar_mass = ${molar_mass}
    gamma = ${gamma}
    mu = 3e-5
    k = 0
  []
[]

[Physics]
  [NavierStokes]
    [FlowSegregated]
      [flow]
        compressibility = 'weakly-compressible'
        velocity_variable = 'vel_x'
        density = 'rho'
        dynamic_viscosity = 'mu'

        initial_velocity = '0 0 0'
        initial_pressure = '${p0}'

        wall_boundaries = 'left right'
        momentum_wall_types = 'noslip noslip'

        momentum_advection_interpolation = 'upwind'
        pressure_two_term_bc_expansion = false
        momentum_two_term_bc_expansion = false
      []
    []
    [FluidHeatTransferSegregated]
      [energy]
        coupled_flow_physics = flow
        system_names = 'energy_system'
        thermal_conductivity = 'k'
        specific_heat = '${cp}'

        initial_temperature = '${T0}'
        energy_wall_types = 'heatflux heatflux'
        energy_wall_functors = '0 0'

        external_heat_source = '${q}'
        energy_advection_interpolation = 'upwind'
        energy_two_term_bc_expansion = false
      []
    []
  []
[]

[FunctorMaterials]
  [props]
    type = NonADGeneralFunctorFluidProps
    fp = helium
    pressure = pressure
    T_fluid = T_fluid
    speed = 1
    porosity = 1
    characteristic_length = 1
  []
  [rho_cp]
    type = ParsedFunctorMaterial
    property_name = 'rho_cp'
    expression = 'rho * ${cp}'
    functor_names = 'rho'
  []
[]

[Postprocessors]
  [mass]
    type = ElementIntegralFunctorPostprocessor
    functor = rho
  []
  [mass_change]
    type = ParsedPostprocessor
    expression = 'mass / ${rho0} - 1'
    pp_names = 'mass'
  []
  [p_avg]
    type = ElementAverageValue
    variable = pressure
  []
  [p_exact]
    type = ParsedPostprocessor
    expression = '${rho0} * ${R_specific} * (${T0} + 20 * t)'
    use_t = true
  []
  [p_error]
    type = ParsedPostprocessor
    expression = 'p_avg / p_exact - 1'
    pp_names = 'p_avg p_exact'
  []
  [T_avg]
    type = ElementAverageValue
    variable = T_fluid
  []
  [T_error]
    type = ParsedPostprocessor
    expression = 'T_avg / (${T0} + 20 * t) - 1'
    pp_names = 'T_avg'
    use_t = true
  []
[]

[Executioner]
  type = PIMPLE
  rhie_chow_user_object = 'ins_rhie_chow_interpolator'
  momentum_systems = 'u_system'
  pressure_system = 'pressure_system'
  energy_system = 'energy_system'
  momentum_equation_relaxation = 0.8
  pressure_variable_relaxation = 0.3
  energy_equation_relaxation = 0.9
  num_iterations = 200
  pressure_absolute_tolerance = 1e-9
  momentum_absolute_tolerance = 1e-9
  energy_absolute_tolerance = 1e-7
  momentum_l_abs_tol = 1e-13
  pressure_l_abs_tol = 1e-13
  energy_l_abs_tol = 1e-13
  momentum_l_tol = 0
  pressure_l_tol = 0
  energy_l_tol = 0
  momentum_petsc_options_iname = '-pc_type'
  momentum_petsc_options_value = 'lu'
  pressure_petsc_options_iname = '-pc_type'
  pressure_petsc_options_value = 'lu'
  energy_petsc_options_iname = '-pc_type'
  energy_petsc_options_value = 'lu'
  continue_on_max_its = true
  dt = 0.1
  num_steps = 5
[]

[Outputs]
  csv = true
[]
