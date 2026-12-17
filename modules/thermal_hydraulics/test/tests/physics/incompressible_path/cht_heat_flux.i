Pin = 101300
dP = -1000
Tin = 350
flux = 5000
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
    outer_wall_type = heat_flux
    heat_flux = ${flux}
    heated_perimeters = '${fparse pi * Do} ${fparse pi * Do}'
  []
[]

[ScalarKernels]
  [T0_pin]
    type = ParsedODEKernel
    expression = 'T0 - ${Tin}'
    variable = T0
  []
  # The outlet is free
  [T3_closure]
    type = ParsedODEKernel
    expression = 'T3 - T2'
    variable = T3
    coupled_variables = 'T2'
  []
  [dP_pin]
    type = ParsedODEKernel
    expression = 'dPc - ${dP}'
    variable = dPc
  []
[]

[Postprocessors]
  [flow]
    type = ScalarVariable
    variable = m1
    execute_on = 'TIMESTEP_END'
  []
  [T_inlet]
    type = ScalarVariable
    variable = T0
    execute_on = 'TIMESTEP_END'
  []
  [T_outlet]
    type = ScalarVariable
    variable = T2
    execute_on = 'TIMESTEP_END'
  []
  [Tw_in1]
    type = ScalarVariable
    variable = Tw1
    execute_on = 'TIMESTEP_END'
  []
  [Tw_out1]
    type = ScalarVariable
    variable = Two1
    execute_on = 'TIMESTEP_END'
  []
  # Heat conducted inward through the wall of segment 1, which at steady state is the applied
  # heat flux times the heated perimeter (the conductivity of the wall is 15 W/m-K)
  [wall_conduction1]
    type = ParsedPostprocessor
    expression = '15 * ${fparse pi * Dm} * (Tw_out1 - Tw_in1) / ${fparse (Do - Di) / 2}'
    pp_names = 'Tw_in1 Tw_out1'
    execute_on = 'TIMESTEP_END'
  []
  [applied1]
    type = ParsedPostprocessor
    expression = '${flux} * ${fparse pi * Do}'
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
