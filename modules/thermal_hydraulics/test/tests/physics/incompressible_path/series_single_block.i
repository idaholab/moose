# One block of four segments, the reference for series_blocks.i
Pin = 101300
Tin = 300
Tw = 360
pump = 2000
R = 0.025
area = '${fparse 3.14159 * R^2}'
perimeter = '${fparse 2 * 3.14159 * R}'

[Mesh]
  type = GeneratedMesh
  dim = 1
  nx = 1
[]

[Variables]
  [Tw]
    family = SCALAR
    initial_condition = ${Tw}
  []
[]

[FluidProperties]
  [water]
    type = Water97FluidProperties
  []
[]

[Physics/ThermalHydraulics/IncompressiblePath]
  [path]
    segment_count = 4
    fp = water
    mass_flow_rate = m1
    reference_pressure_drop = dPc
    initial_temperatures = '${Tin} ${Tin} ${Tin} ${Tin} ${Tin} ${Tin}'
    initial_mass_flow_rate = 1
    initial_pressure_drop = 0
    wall_temperatures = 'Tw Tw Tw Tw'
    reference_pressure = ${Pin}
    flow_areas = '${area} ${area} ${area} ${area}'
    wetted_perimeters = '${perimeter} ${perimeter} ${perimeter} ${perimeter}'
    lengths = '1 2 1 2'
    forms_losses = '0 1 0 0.5'
    height_changes = '0 0.5 -0.5 0'
    pump_pressures = '0 0 ${pump} 0'
  []
[]

[ScalarKernels]
  [Tw_pin]
    type = ParsedODEKernel
    expression = 'Tw - ${Tw}'
    variable = Tw
  []
  [Tin_pin]
    type = ParsedODEKernel
    expression = 'T0 - ${Tin}'
    variable = T0
  []
  [Tout_closure]
    type = ParsedODEKernel
    expression = 'T5 - T4'
    variable = T5
    coupled_variables = 'T4'
  []
  [dP_pin]
    type = ParsedODEKernel
    expression = 'dPc - 0'
    variable = dPc
  []
[]

[Postprocessors]
  [flow]
    type = ScalarVariable
    variable = m1
    execute_on = 'TIMESTEP_END'
  []
  [T_seg1]
    type = ScalarVariable
    variable = T1
    execute_on = 'TIMESTEP_END'
  []
  [T_seg2]
    type = ScalarVariable
    variable = T2
    execute_on = 'TIMESTEP_END'
  []
  [T_seg3]
    type = ScalarVariable
    variable = T3
    execute_on = 'TIMESTEP_END'
  []
  [T_seg4]
    type = ScalarVariable
    variable = T4
    execute_on = 'TIMESTEP_END'
  []
[]

[Executioner]
  type = Transient
  end_time = 4000
  [TimeStepper]
    type = IterationAdaptiveDT
    growth_factor = 1.4
    dt = 5
  []
  solve_type = 'PJFNK'
  nl_abs_tol = 1e-10
  l_tol = 1e-07
[]

[Outputs]
  [out]
    type = CSV
    execute_on = 'FINAL'
  []
[]
