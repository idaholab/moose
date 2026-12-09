# Problem shared by quad_assembly.i and quad_core.i: heated, ducted 3x3 and 4x4 water assemblies
# whose pin power SCMQuadPowerAux sets from a total power and a radial profile per assembly. The
# including input defines the mesh, 'inlet' (the inlet boundaries), 'assembly' (the assembly that
# the postprocessors report), 'center' (a center channel of that assembly), 'power', and 'profile'.
T_in = 359.15
P_out = 4.923e6
mass_flux_in = '${fparse 1e+6 * 17.00 / 3600.}'
pitch = 0.014605
pin_diameter = 0.012
side_gap = 0.0015875
length = 0.5

[FluidProperties]
  [water]
    type = Water97FluidProperties
  []
[]

[SubChannel]
  type = QuadSubChannel1PhaseProblem
  fp = water
  n_blocks = 1
  compute_density = true
  compute_viscosity = true
  compute_power = true
  P_out = ${P_out}
  implicit = true
  segregated = false
  friction_closure = 'MATRA'
  mixing_closure = 'constant_beta'
  pin_HTC_closure = 'Dittus-Boelter'
  duct_HTC_closure = 'Dittus-Boelter'
[]

[SCMClosures]
  [MATRA]
    type = SCMFrictionMATRA
  []
  [Dittus-Boelter]
    type = SCMHTCDittusBoelter
  []
  [constant_beta]
    type = SCMMixingConstantBeta
    beta = 0.08
    CT = 2.6
  []
[]

[ICs]
  [duct_heat_flux_ic]
    type = ConstantIC
    variable = duct_heat_flux
    value = 5000
  []
  [T_ic]
    type = ConstantIC
    variable = T
    value = ${T_in}
  []
  [Dpin_ic]
    type = ConstantIC
    variable = Dpin
    value = ${pin_diameter}
  []
  [P_ic]
    type = ConstantIC
    variable = P
    value = 0.0
  []
  [Viscosity_ic]
    type = ViscosityIC
    variable = mu
    p = ${P_out}
    T = T
    fp = water
  []
  [rho_ic]
    type = RhoFromPressureTemperatureIC
    variable = rho
    p = ${P_out}
    T = T
    fp = water
  []
  [h_ic]
    type = SpecificEnthalpyFromPressureTemperatureIC
    variable = h
    p = ${P_out}
    T = T
    fp = water
  []
  [mdot_ic]
    type = ConstantIC
    variable = mdot
    value = 0.0
  []
[]

[AuxKernels]
  [q_prime_aux]
    type = SCMQuadPowerAux
    variable = q_prime
    power = ${power}
    filename = ${profile}
    execute_on = 'initial timestep_begin'
  []
  [T_in_bc]
    type = ConstantAux
    variable = T
    boundary = ${inlet}
    value = ${T_in}
    execute_on = 'timestep_begin'
  []
  [mdot_in_bc]
    type = SCMMassFlowRateAux
    variable = mdot
    boundary = ${inlet}
    area = S
    mass_flux = ${mass_flux_in}
    execute_on = 'timestep_begin'
  []
[]

[Postprocessors]
  [T_center_out]
    type = SubChannelPointValue
    variable = T
    index = ${center}
    height = ${length}
    assembly = ${assembly}
  []
  [T_mean_out]
    type = SCMPlanarMean
    variable = T
    height = ${length}
    assembly = ${assembly}
  []
  [mdot_corner_out]
    type = SubChannelPointValue
    variable = mdot
    index = 0
    height = ${length}
    assembly = ${assembly}
  []
[]

[Executioner]
  type = Steady
[]

[Outputs]
  csv = true
[]
