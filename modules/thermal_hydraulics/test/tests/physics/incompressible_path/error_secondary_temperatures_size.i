Pin = 101300
dP = -1000
Tin = 350
Tamb = 293.15
Di = 0.05
Do = 0.06
Dm = '${fparse (Di + Do) / 2}'
area = '${fparse pi / 4 * Di^2}'
area_in = '${fparse pi / 4 * (Dm^2 - Di^2)}'
area_out = '${fparse pi / 4 * (Do^2 - Dm^2)}'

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
  [loop]
    segment_count = 2
    fp = water
    mass_flow_rate = m1
    reference_pressure_drop = dPc
    reference_pressure = ${Pin}
    flow_areas = '${area} ${area}'
    wetted_perimeters = '${fparse pi * Di} ${fparse pi * Di}'
    lengths = '1 1'
    initial_temperatures = '${Tin} ${Tin} ${Tin} ${Tin}'
    initial_mass_flow_rate = 1
    initial_pressure_drop = ${dP}
    pipe_wall_CHT = true
    initial_inner_wall_temperatures = '${Tin} ${Tin}'
    initial_outer_wall_temperatures = '${Tin} ${Tin}'
    solid_properties = wall_sp
    inner_wall_areas = '${area_in} ${area_in}'
    outer_wall_areas = '${area_out} ${area_out}'
    interface_perimeters = '${fparse pi * Dm} ${fparse pi * Dm}'
    wall_thicknesses = '${fparse (Do - Di) / 2} ${fparse (Do - Di) / 2}'
    outer_wall_type = coupled_convective
    secondary_mass_flow_rate = m2
    secondary_temperatures = 'Ts0 Ts1'
    secondary_wetted_perimeters = '0.3 0.3'
    secondary_htcs = '100 100'
  []
[]

[ScalarKernels]
  [T0_pin]
    type = ParsedODEKernel
    expression = 'T0 - ${Tin}'
    variable = T0
  []
  [T3_pin]
    type = ParsedODEKernel
    expression = 'T3 - ${Tin}'
    variable = T3
  []
  [dP_pin]
    type = ParsedODEKernel
    expression = 'dPc - ${dP}'
    variable = dPc
  []
[]

[Postprocessors]
  [m]
    type = ScalarVariable
    variable = m1
    execute_on = 'TIMESTEP_END'
  []
  [pp_T1]
    type = ScalarVariable
    variable = T1
    execute_on = 'TIMESTEP_END'
  []
  [pp_T2]
    type = ScalarVariable
    variable = T2
    execute_on = 'TIMESTEP_END'
  []
  [pp_Tw1]
    type = ScalarVariable
    variable = Tw1
    execute_on = 'TIMESTEP_END'
  []
  [pp_Two1]
    type = ScalarVariable
    variable = Two1
    execute_on = 'TIMESTEP_END'
  []
[]

[Executioner]
  type = Transient
  end_time = 2000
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
