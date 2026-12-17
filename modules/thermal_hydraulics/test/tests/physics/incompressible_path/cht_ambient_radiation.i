Pin = 101300
dP = -1000
Tin = 450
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
    outer_wall_type = ambient
    T_ambient = ${Tamb}
    htc_ambient = 50
    emissivity = 0.8
    ambient_perimeters = '${fparse pi * Do} ${fparse pi * Do}'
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
  [Tw_out2]
    type = ScalarVariable
    variable = Two2
    execute_on = 'TIMESTEP_END'
  []
  # Heat entering the outer node of segment 1: radial conduction from the inner node, and axial
  # conduction from the outer node of segment 2 (which has the same area and is one length away)
  [wall_conduction1]
    type = ParsedPostprocessor
    expression = '15 * ${fparse pi * Dm} * (Tw_in1 - Tw_out1) / ${fparse (Do - Di) / 2} + 15 * ${area_out} * (Tw_out2 - Tw_out1) / 1'
    pp_names = 'Tw_in1 Tw_out1 Tw_out2'
    execute_on = 'TIMESTEP_END'
  []
  # Heat lost from the outer surface by convection and by radiation, where 5.670374419e-8 is the
  # Stefan-Boltzmann constant [W/m^2-K^4] and 0.8 is the emissivity
  [convective_loss1]
    type = ParsedPostprocessor
    expression = '50 * ${fparse pi * Do} * (Tw_out1 - ${Tamb})'
    pp_names = 'Tw_out1'
    execute_on = 'TIMESTEP_END'
  []
  [radiative_loss1]
    type = ParsedPostprocessor
    expression = '5.670374419e-8 * 0.8 * ${fparse pi * Do} * (Tw_out1^4 - ${Tamb}^4)'
    pp_names = 'Tw_out1'
    execute_on = 'TIMESTEP_END'
  []
  # Flag that is 1 if the relative imbalance between the heat entering the outer node and the heat
  # lost is below 1e-8
  [balance_within_tolerance1]
    type = ParsedPostprocessor
    expression = 'if(abs((wall_conduction1 - convective_loss1 - radiative_loss1) / wall_conduction1) < 1e-8, 1, 0)'
    pp_names = 'wall_conduction1 convective_loss1 radiative_loss1'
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
