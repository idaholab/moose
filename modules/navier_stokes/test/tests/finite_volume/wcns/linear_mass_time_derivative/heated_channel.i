# Heated ideal-gas helium channel, solved with the linear FV PIMPLE solver.
# A uniform heat source switched on at t = 0 expands the gas in the channel. The low-Mach
# solution, with rho = p0 / (R T) and G = q R / (cp p0):
#   u(x) = u_in + G x;
#   the gas present at t = 0 heats as T = T_in exp(G t) until the inlet front reaches the outlet
#   at t_f = ln(1 + G L / u_in) / G = 0.81 s;
#   outlet mass flow rho_in (u_in + G L) exp(-G t) for t < t_f, rho_in u_in afterwards.
# q is chosen so that the steady outlet temperature is 1.5 T_in.
# The exact postprocessors only apply to the plain channel, eps = 1; the porous variant only checks
# the discrete mass and energy balances.

L = 1
p0 = 7e6
T_in = 500
u_in = 1
molar_mass = 4.0026e-3
gamma = 1.66667
R_specific = '${fparse 8.3144598 / molar_mass}'
cp = '${fparse gamma * R_specific / (gamma - 1)}'
rho_in = '${fparse p0 / (R_specific * T_in)}'
q = '${fparse 0.5 * rho_in * u_in * cp * T_in / L}'
G = '${fparse q * R_specific / (cp * p0)}'
t_f = '${fparse log(1 + G * L / u_in) / G}'

# Density pressure argument: the fixed thermodynamic pressure, or the solved pressure
density_pressure = ${p0}
# Porosity, the velocity variable and the Rhie-Chow interpolator change in the porous variant
eps = 1
vel = 'vel_x'
rc = 'ins_rhie_chow_interpolator'

[Mesh]
  [gen]
    type = GeneratedMeshGenerator
    dim = 1
    xmin = 0
    xmax = ${L}
    nx = 20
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
    # No conduction, so the energy balance is advection, storage and the source only
    k = 0
  []
[]

[Physics]
  [NavierStokes]
    [FlowSegregated]
      [flow]
        compressibility = 'weakly-compressible'
        velocity_variable = ${vel}
        density = 'rho'
        dynamic_viscosity = 'mu'

        initial_velocity = '${u_in} 0 0'
        initial_pressure = '${p0}'

        inlet_boundaries = 'left'
        momentum_inlet_types = 'fixed-velocity'
        momentum_inlet_functors = '${u_in}'

        outlet_boundaries = 'right'
        momentum_outlet_types = 'fixed-pressure'
        pressure_functors = '${p0}'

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
        # The temperature form needs a constant specific heat
        specific_heat = '${cp}'

        initial_temperature = '${T_in}'
        energy_inlet_types = 'fixed-temperature'
        energy_inlet_functors = '${T_in}'

        # Per total volume, so that the fluid sees q
        external_heat_source = '${fparse eps * q}'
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
    pressure = ${density_pressure}
    T_fluid = T_fluid
    speed = 1
    porosity = ${eps}
    characteristic_length = 1
  []
  [rho_cp]
    type = ParsedFunctorMaterial
    property_name = 'rho_cp'
    expression = 'rho * ${cp}'
    functor_names = 'rho'
  []
[]

[AuxVariables]
  [drho_stored_dt]
    type = MooseVariableFVReal
  []
[]

[AuxKernels]
  # The flow Physics names the stored density '<Physics name>_rho_stored'
  [drho_stored_dt]
    type = TimeDerivativeAux
    variable = drho_stored_dt
    functor = flow_rho_stored
    execute_on = 'TIMESTEP_END'
  []
[]

[Postprocessors]
  # Boundary flow rates use the outward normal, so the inlet ones are negative
  [mdot_in]
    type = VolumetricFlowRate
    boundary = left
    vel_x = ${vel}
    advected_quantity = rho
    rhie_chow_user_object = ${rc}
  []
  [mdot_out]
    type = VolumetricFlowRate
    boundary = right
    vel_x = ${vel}
    advected_quantity = rho
    rhie_chow_user_object = ${rc}
  []
  # Mass storage rate from the time integrator's derivative of the stored density, the same one
  # the mass time derivative kernel uses, so that the balance is exact for any time scheme
  [dmass_dt]
    type = ElementIntegralFunctorPostprocessor
    functor = drho_stored_dt
    prefactor = ${eps}
  []
  # Discrete mass balance defect, relative to the inlet mass flow
  [mass_defect]
    type = ParsedPostprocessor
    expression = '(dmass_dt + mdot_in + mdot_out) / ${fparse rho_in * u_in}'
    pp_names = 'dmass_dt mdot_in mdot_out'
  []
  # Energy stored per unit area, eps rho cp T, and the energy balance defect relative to the
  # heating. For an ideal gas at the thermodynamic pressure, rho cp T is constant, so the balance
  # is outflow = heating; the spurious h d(rho)/dt of a missing mass time derivative breaks it.
  [energy]
    type = ElementIntegralFunctorPostprocessor
    functor = eps_rho_cp_T
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [denergy_dt]
    type = ChangeOverTimePostprocessor
    postprocessor = energy
    divide_by_dt = true
  []
  [energy_in]
    type = VolumetricFlowRate
    boundary = left
    vel_x = ${vel}
    advected_quantity = rho_cp_T
    rhie_chow_user_object = ${rc}
  []
  [energy_out]
    type = VolumetricFlowRate
    boundary = right
    vel_x = ${vel}
    advected_quantity = rho_cp_T
    rhie_chow_user_object = ${rc}
  []
  [energy_defect]
    type = ParsedPostprocessor
    expression = '(denergy_dt + energy_in + energy_out - ${fparse eps * q * L}) / ${fparse eps * q * L}'
    pp_names = 'denergy_dt energy_in energy_out'
  []
  [T_out]
    type = ElementExtremeFunctorValue
    functor = T_fluid
    value_type = max
  []
  [T_out_exact]
    type = ParsedPostprocessor
    expression = 'if(t < ${t_f}, ${T_in} * exp(${G} * t), 1.5 * ${T_in})'
    use_t = true
  []
  [mdot_out_exact]
    type = ParsedPostprocessor
    expression = 'if(t < ${t_f}, ${rho_in} * (${u_in} + ${G} * ${L}) * exp(-${G} * t), ${rho_in} * ${u_in})'
    use_t = true
  []
[]

[FunctorMaterials]
  [rho_cp_T]
    type = ParsedFunctorMaterial
    property_name = 'rho_cp_T'
    expression = 'rho * ${cp} * T_fluid'
    functor_names = 'rho T_fluid'
  []
  [eps_rho_cp_T]
    type = ParsedFunctorMaterial
    property_name = 'eps_rho_cp_T'
    expression = '${eps} * rho * ${cp} * T_fluid'
    functor_names = 'rho T_fluid'
  []
[]

[Executioner]
  type = PIMPLE
  rhie_chow_user_object = ${rc}
  momentum_systems = 'u_system'
  pressure_system = 'pressure_system'
  energy_system = 'energy_system'
  momentum_equation_relaxation = 0.8
  pressure_variable_relaxation = 0.3
  energy_equation_relaxation = 0.9
  num_iterations = 200
  # The energy residual scales like rho cp T ~ 1e7, so 1e-8 is close to its round-off floor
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
  dt = 0.1
  num_steps = 10
  continue_on_max_its = true
[]

[Outputs]
  csv = true
[]
