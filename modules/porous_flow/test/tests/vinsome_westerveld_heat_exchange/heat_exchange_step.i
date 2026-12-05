# Verification of PorousFlowVinsomeWesterveldHeatExchange.
#
# A fracture (one element, no fluid, no conduction along it) has heat capacity C = 1 J/m^3/K
# (PorousFlowMatrixInternalEnergy with density = 1 and specific_heat_capacity = 1, porosity = 0)
# and starts at T = 50.  The matrix on its two faces starts at matrix_reference_temperature = 200,
# with volumetric heat capacity rho_c = 7/26 and diffusivity kappa = 1E-6.  Heat flows from the
# matrix into the fracture, so with implicit Euler time stepping
#
#   C (T - T_old) + 2 rho_c (I - I_old) = 0
#
# where I is the matrix heat content computed by PorousFlowPorosityVinsomeWesterveld.  Energy is
# therefore conserved exactly: C (T - 50) = -2 rho_c I at every time step.
#
# First time step, by hand (dt = 4E6, as in the hand calculation in
# ../poroperm/vinsome_westerveld.i): a = kappa dt = 4, d = sqrt(kappa t) / 2 = 1, and
# I = 13 theta / 7 with theta = T - 200, so
#   (T - 50) + 2 (7/26) (13/7) (T - 200) = 0,  that is  (T - 50) + (T - 200) = 0,  T = 125
#
# Later steps were computed independently in Python (from the same Vinsome-Westerveld equations),
# giving T = 125, 143.6510697, 153.1375527, 158.9471323, 162.9341308 at t = 4E6, ..., 2E7.
#
# With matrix_thickness = 1 (the heat_exchange_step_thickness test) the matrix is a layer with an
# insulated far side, which holds only a finite amount of heat.  T then approaches the
# equilibrium C (T - 50) = -2 rho_c L (T - 200), that is T = 102.5, and the Python values are
# T = 99.83716629, 102.3233114, 102.4876735, 102.4988828, 102.4997687.
[GlobalParams]
  PorousFlowDictator = dictator
[]

[Mesh]
  [gmg]
    type = GeneratedMeshGenerator
    dim = 1
  []
[]

[UserObjects]
  [dictator]
    type = PorousFlowDictator
    porous_flow_vars = T
    number_fluid_phases = 0
    number_fluid_components = 0
  []
[]

[Variables]
  [T]
    initial_condition = 50
  []
[]

[Kernels]
  [energy_dot]
    type = PorousFlowEnergyTimeDerivative
    variable = T
  []
  [heat_from_matrix]
    type = PorousFlowVinsomeWesterveldHeatExchange
    variable = T
    matrix_volumetric_heat_capacity = 0.2692307692307692 # 7/26
    number_of_faces = 2
  []
[]

[Materials]
  [temperature]
    type = PorousFlowTemperature
    temperature = T
  []
  [porosity]
    type = PorousFlowPorosityVinsomeWesterveld
    porosity_ref = 0
    thermal_opening_coeff = 0
    matrix_thermal_diffusivity = 1E-6
    matrix_reference_temperature = 200
  []
  [rock_heat]
    type = PorousFlowMatrixInternalEnergy
    density = 1
    specific_heat_capacity = 1
  []
[]

[Postprocessors]
  [T]
    type = PointValue
    variable = T
    point = '0 0 0'
    execute_on = 'initial timestep_end'
  []
[]

[Preconditioning]
  [smp]
    type = SMP
    full = true
  []
[]

[Executioner]
  type = Transient
  solve_type = NEWTON
  dt = 4E6
  num_steps = 5
  nl_abs_tol = 1E-10
[]

[Outputs]
  csv = true
[]
