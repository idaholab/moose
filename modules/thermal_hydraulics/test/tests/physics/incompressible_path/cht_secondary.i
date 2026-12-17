Pin = 101300
dP = -1000
Tin = 350
Tsec = 290
m_sec = 0.5
m_pri = 1.0
Di = 0.05
Do = 0.06
Dm = '${fparse (Di + Do) / 2}'
area = '${fparse pi / 4 * Di^2}'
area_in = '${fparse pi / 4 * (Dm^2 - Di^2)}'
area_out = '${fparse pi / 4 * (Do^2 - Dm^2)}'
Dsi = 0.08
area_sec = 0.003

[Mesh]
  type = GeneratedMesh
  dim = 1
  nx = 1
[]

[FluidProperties]
  [water]
    type = Water97FluidProperties
  []
[]

[SolidProperties]
  [wall_sp]
    type = ThermalFunctionSolidProperties
    k = 15
    cp = 500
    rho = 8000
  []
[]

[Physics/ThermalHydraulics/IncompressiblePath]
  # Primary side, with a pipe wall that exchanges heat with the secondary side
  [primary]
    segment_count = 2
    segment_offset = 0
    operate_on_mass = false
    fp = water
    mass_flow_rate = m1
    reference_pressure_drop = dP1
    reference_pressure = ${Pin}
    flow_areas = '${area} ${area}'
    wetted_perimeters = '${fparse pi * Di} ${fparse pi * Di}'
    lengths = '1 1'
    initial_temperatures = '${Tin} ${Tin} ${Tin} ${Tin}'
    initial_mass_flow_rate = ${m_pri}
    initial_pressure_drop = ${dP}
    pipe_wall_CHT = true
    initial_inner_wall_temperatures = '${Tin} ${Tin}'
    initial_outer_wall_temperatures = '${Tsec} ${Tsec}'
    solid_properties = wall_sp
    inner_wall_areas = '${area_in} ${area_in}'
    outer_wall_areas = '${area_out} ${area_out}'
    interface_perimeters = '${fparse pi * Dm} ${fparse pi * Dm}'
    wall_thicknesses = '${fparse (Do - Di) / 2} ${fparse (Do - Di) / 2}'
    outer_wall_type = coupled_convective
    secondary_mass_flow_rate = m2
    secondary_temperatures = 'T10 T11 T12 T13'
    secondary_wetted_perimeters = '${fparse pi * Dsi} ${fparse pi * Dsi}'
    secondary_htcs = 'secondary_htc1 secondary_htc2'
  []
  # Secondary side, whose wall is the outer wall node of the primary side
  [secondary]
    segment_count = 2
    segment_offset = 10
    fp = water
    operate_on_mass = false
    mass_flow_rate = m2
    reference_pressure_drop = dP2
    reference_pressure = ${Pin}
    flow_areas = '${area_sec} ${area_sec}'
    wetted_perimeters = '${fparse pi * Dsi} ${fparse pi * Dsi}'
    lengths = '1 1'
    initial_temperatures = '${Tsec} ${Tsec} ${Tsec} ${Tsec}'
    initial_mass_flow_rate = ${m_sec}
    initial_pressure_drop = ${dP}
    wall_temperatures = 'Two1 Two2'
  []
[]

[ScalarKernels]
  # Both inlets, both mass flow rates and the pressure drops are prescribed
  [T0_pin]
    type = ParsedODEKernel
    expression = 'T0 - ${Tin}'
    variable = T0
  []
  [T3_closure]
    type = ParsedODEKernel
    expression = 'T3 - T2'
    variable = T3
    coupled_variables = 'T2'
  []
  [T10_pin]
    type = ParsedODEKernel
    expression = 'T10 - ${Tsec}'
    variable = T10
  []
  [T13_closure]
    type = ParsedODEKernel
    expression = 'T13 - T12'
    variable = T13
    coupled_variables = 'T12'
  []
  [m2_pin]
    type = ParsedODEKernel
    expression = 'm2 - ${m_sec}'
    variable = m2
  []
  [m1_pin]
    type = ParsedODEKernel
    expression = 'm1 - ${m_pri}'
    variable = m1
  []
[]

[Postprocessors]
  [flow_primary]
    type = ScalarVariable
    variable = m1
    execute_on = 'TIMESTEP_END'
  []
  [T_primary_in]
    type = ScalarVariable
    variable = T0
    execute_on = 'TIMESTEP_END'
  []
  [T_primary_out]
    type = ScalarVariable
    variable = T2
    execute_on = 'TIMESTEP_END'
  []
  [T_secondary_in]
    type = ScalarVariable
    variable = T10
    execute_on = 'TIMESTEP_END'
  []
  [T_secondary_out]
    type = ScalarVariable
    variable = T12
    execute_on = 'TIMESTEP_END'
  []
  # Heat given up by the primary fluid and gained by the secondary fluid, both from the fluid
  # temperature change with a specific heat of 4180 J/kg-K, which is representative of water
  # between 290 K and 350 K
  [heat_lost_primary]
    type = ParsedPostprocessor
    expression = 'flow_primary * 4180 * (T_primary_in - T_primary_out)'
    pp_names = 'flow_primary T_primary_in T_primary_out'
    execute_on = 'TIMESTEP_END'
  []
  [heat_gained_secondary]
    type = ParsedPostprocessor
    expression = '${m_sec} * 4180 * (T_secondary_out - T_secondary_in)'
    pp_names = 'T_secondary_in T_secondary_out'
    execute_on = 'TIMESTEP_END'
  []
[]

[Executioner]
  type = Transient
  end_time = 8000
  [TimeStepper]
    type = IterationAdaptiveDT
    growth_factor = 1.4
    dt = 5
  []
  solve_type = 'PJFNK'
  nl_abs_tol = 1e-09
  l_tol = 1e-07
[]

[Outputs]
  [out]
    type = CSV
    execute_on = 'FINAL'
  []
[]
