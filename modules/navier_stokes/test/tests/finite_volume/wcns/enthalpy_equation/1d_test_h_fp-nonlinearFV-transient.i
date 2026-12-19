# Transient version of 1d_test_h_fp-nonlinearFV.i, with the fluid properties functor material
# created by the flow Physics. When solving for enthalpy, the fluid temperature is a functor material
# property without a time derivative, so the density time derivative must be computed from the
# pressure and specific enthalpy time derivatives.

L = 30
nx = 60
bulk_u = 0.01
p_ref = 101325.0
T_in = 860.
q_source = 20000.
advected_interp_method = 'upwind'

[Mesh]
  [gmg]
    type = GeneratedMeshGenerator
    dim = 1
    xmin = 0
    xmax = ${L}
    nx = ${nx}
  []
[]

[Physics]
  [NavierStokes]
    [Flow]
      [flow]
        compressibility = 'weakly-compressible'

        velocity_variable = 'vel_x'

        density = 'rho'
        dynamic_viscosity = 'mu'
        fp = 'lead'

        initial_velocity = '${bulk_u} 0 0'
        initial_pressure = '${p_ref}'

        inlet_boundaries = 'left'
        momentum_inlet_types = 'flux-velocity'
        flux_inlet_pps = '${bulk_u}'

        outlet_boundaries = 'right'
        momentum_outlet_types = 'fixed-pressure'
        pressure_functors = '${p_ref}'

        momentum_advection_interpolation = ${advected_interp_method}
        pressure_two_term_bc_expansion = false
        momentum_two_term_bc_expansion = false
      []
    []
    [FluidHeatTransfer]
      [energy]
        coupled_flow_physics = flow

        solve_for_enthalpy = true

        fp = 'lead'
        thermal_conductivity = 'k'
        specific_heat = 'cp'

        initial_temperature = '${T_in}'

        energy_inlet_types = 'flux-velocity'
        # specifies inlet temperature, not inlet enthalpy
        energy_inlet_functors = '${T_in}'

        # Source term
        external_heat_source = source_func

        # Numerical scheme
        energy_advection_interpolation = ${advected_interp_method}
        energy_two_term_bc_expansion = true
      []
    []
  []
[]

[FluidProperties]
  [lead]
    type = LeadFluidProperties
  []
[]

[FunctorMaterials]
  [source_func]
    type = ADParsedFunctorMaterial
    property_name = source_func
    expression = ${q_source}
  []
[]

[Postprocessors]
  [T_out]
    type = ADElementExtremeFunctorValue
    functor = 'T_fluid'
    value_type = max
  []
  [rho_dot_min]
    type = ADElementExtremeFunctorValue
    functor = 'drho_dt'
    value_type = min
  []
[]

[Executioner]
  type = Transient
  solve_type = NEWTON
  dt = 100
  num_steps = 3

  petsc_options_iname = '-pc_type -pc_factor_shift_type'
  petsc_options_value = 'lu NONZERO'
[]

[Outputs]
  [out]
    type = CSV
    hide = 'area_pp_left'
  []
[]
