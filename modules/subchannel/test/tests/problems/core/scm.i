# Problem shared by assembly.i, core.i, and core_mixed.i. The including input defines the mesh, in
# which every assembly has a duct unless a test removes it, 'inlet' (the inlet boundaries), and
# 'assembly' (the assembly that the postprocessors report).
T_in = 667.15
outlet_pressure = 1.01325e5
q_prime = 1000.0
mass_flux_in = 3500.0
# Heat flux into the coolant through the duct wall [W/m^2]
duct_heat_flux = 1000.0
core_length = 1.145
pin_diameter = 0.024638

[FluidProperties]
  [sodium]
    type = PBSodiumFluidProperties
  []
[]

[SubChannel]
  type = TriSubChannel1PhaseProblem
  fp = sodium
  n_blocks = 1
  P_out = ${outlet_pressure}
  compute_density = true
  compute_viscosity = true
  compute_power = true
  implicit = true
  segregated = false
  interpolation_scheme = upwind
  gravity = counter_flow
  friction_closure = uctd_friction
  mixing_closure = kim_chung_mixing
  pin_HTC_closure = kazimi_carelli_htc
  duct_HTC_closure = kazimi_carelli_htc
  P_tol = 1.0e-8
  T_tol = 1.0e-8
  rtol = 1.0e-10
  atol = 1.0e-10
[]

[SCMClosures]
  [uctd_friction]
    type = SCMFrictionChenTodreas
  []
  [kim_chung_mixing]
    type = SCMMixingKimAndChung
  []
  [kazimi_carelli_htc]
    type = SCMHTCKazimiCarelli
  []
[]

[ICs]
  [q_prime_ic]
    type = ConstantIC
    variable = q_prime
    value = ${q_prime}
  []
  [Dpin_ic]
    type = ConstantIC
    variable = Dpin
    value = ${pin_diameter}
  []
  [duct_heat_flux_ic]
    type = ConstantIC
    variable = duct_heat_flux
    value = ${duct_heat_flux}
  []
  [T_ic]
    type = ConstantIC
    variable = T
    value = ${T_in}
  []
  [P_ic]
    type = ConstantIC
    variable = P
    value = 0.0
  []
  [mu_ic]
    type = ViscosityIC
    variable = mu
    p = ${outlet_pressure}
    T = T
    fp = sodium
  []
  [rho_ic]
    type = RhoFromPressureTemperatureIC
    variable = rho
    p = ${outlet_pressure}
    T = T
    fp = sodium
  []
  [h_ic]
    type = SpecificEnthalpyFromPressureTemperatureIC
    variable = h
    p = ${outlet_pressure}
    T = T
    fp = sodium
  []
  [mdot_ic]
    type = ConstantIC
    variable = mdot
    value = 0.0
  []
[]

[AuxKernels]
  [inlet_temperature]
    type = ConstantAux
    variable = T
    boundary = ${inlet}
    value = ${T_in}
    execute_on = timestep_begin
  []
  [inlet_mass_flow]
    type = SCMMassFlowRateAux
    variable = mdot
    boundary = ${inlet}
    area = S
    mass_flux = ${mass_flux_in}
    execute_on = timestep_begin
  []
[]

[Postprocessors]
  # Channel 0 is a center channel in every triangular assembly
  [T_center_out]
    type = SubChannelPointValue
    variable = T
    index = 0
    height = ${core_length}
    assembly = ${assembly}
  []
  [mdot_center_out]
    type = SubChannelPointValue
    variable = mdot
    index = 0
    height = ${core_length}
    assembly = ${assembly}
  []
  [T_mean_out]
    type = SCMPlanarMean
    variable = T
    height = ${core_length}
    assembly = ${assembly}
  []
[]

[Executioner]
  type = Steady
[]

[Outputs]
  csv = true
[]
