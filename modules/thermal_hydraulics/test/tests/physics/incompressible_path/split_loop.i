# A heated flow path splits into four cooled flow paths, which rejoin at the inlet of the heated
# path, forming a closed loop. The heated path operates on the reference pressure drop, dPc,
# that the four cooled paths share, and its mass flow rate is the sum of the four others.

Pin = 101300
pump = 3000
Tw_hot = 400
Tw_cold = 300
Tinit = 330
dPinit = -3000
minit = 1.0

R = 0.025
area = '${fparse 3.14159 * R^2}'
perimeter = '${fparse 2 * 3.14159 * R}'

[Mesh]
  type = GeneratedMesh
  dim = 1
  nx = 1
[]

[Variables]
  # Prescribed wall temperatures, held by the closures below
  [Twh]
    family = SCALAR
    initial_condition = ${Tw_hot}
  []
  [Twc]
    family = SCALAR
    initial_condition = ${Tw_cold}
  []
  # The temperatures at the split and merge junctions, shared by all blocks
  [Tsplit]
    family = SCALAR
    initial_condition = ${Tinit}
  []
  [Tmerge]
    family = SCALAR
    initial_condition = ${Tinit}
  []
[]

[FluidProperties]
  [water]
    type = Water97FluidProperties
  []
[]

[Physics/ThermalHydraulics/IncompressiblePath]
  # Heated path, which operates on and creates the shared reference pressure drop
  [heated]
    segment_count = 1
    segment_offset = 10
    operate_on_mass = false
    fp = water
    mass_flow_rate = mH
    reference_pressure_drop = dPc
    initial_mass_flow_rate = ${minit}
    initial_pressure_drop = ${dPinit}
    upstream_temperature = Tmerge
    downstream_temperature = Tsplit
    initial_temperatures = ${Tinit}
    wall_temperatures = Twh
    reference_pressure = ${Pin}
    flow_areas = ${area}
    wetted_perimeters = ${perimeter}
    lengths = 1
    pump_pressures = ${pump}
  []
  [cooled1]
    segment_count = 1
    segment_offset = 20
    create_pressure_drop = false
    fp = water
    mass_flow_rate = m1
    reference_pressure_drop = dPc
    initial_mass_flow_rate = ${minit}
    upstream_temperature = Tsplit
    downstream_temperature = Tmerge
    initial_temperatures = ${Tinit}
    wall_temperatures = Twc
    reference_pressure = ${Pin}
    flow_areas = ${area}
    wetted_perimeters = ${perimeter}
    lengths = 2
  []
  [cooled2]
    segment_count = 1
    segment_offset = 30
    create_pressure_drop = false
    fp = water
    mass_flow_rate = m2
    reference_pressure_drop = dPc
    initial_mass_flow_rate = ${minit}
    upstream_temperature = Tsplit
    downstream_temperature = Tmerge
    initial_temperatures = ${Tinit}
    wall_temperatures = Twc
    reference_pressure = ${Pin}
    flow_areas = ${area}
    wetted_perimeters = ${perimeter}
    lengths = 2
  []
  [cooled3]
    segment_count = 1
    segment_offset = 40
    create_pressure_drop = false
    fp = water
    mass_flow_rate = m3
    reference_pressure_drop = dPc
    initial_mass_flow_rate = ${minit}
    upstream_temperature = Tsplit
    downstream_temperature = Tmerge
    initial_temperatures = ${Tinit}
    wall_temperatures = Twc
    reference_pressure = ${Pin}
    flow_areas = ${area}
    wetted_perimeters = ${perimeter}
    lengths = 2
  []
  [cooled4]
    segment_count = 1
    segment_offset = 50
    create_pressure_drop = false
    fp = water
    mass_flow_rate = m4
    reference_pressure_drop = dPc
    initial_mass_flow_rate = ${minit}
    upstream_temperature = Tsplit
    downstream_temperature = Tmerge
    initial_temperatures = ${Tinit}
    wall_temperatures = Twc
    reference_pressure = ${Pin}
    flow_areas = ${area}
    wetted_perimeters = ${perimeter}
    lengths = 2
  []
[]

[ScalarKernels]
  [Twh_pin]
    type = ParsedODEKernel
    expression = 'Twh - ${Tw_hot}'
    variable = Twh
  []
  [Twc_pin]
    type = ParsedODEKernel
    expression = 'Twc - ${Tw_cold}'
    variable = Twc
  []
  # Mass conservation at the split and the merge
  [mass_sum]
    type = ParsedODEKernel
    expression = 'mH - m1 - m2 - m3 - m4'
    variable = mH
    coupled_variables = 'm1 m2 m3 m4'
  []
  # No energy transfer at the junctions: each junction takes the mean temperature of the adjacent
  # segments that flow into it, weighted by their mass flow rates, in either flow direction.
  # The inflow of a branch with mass flow rate m is (s * m + m^2 / sqrt(m^2 + 1e-8)) / 2, where
  # s = +1 if the branch ends at the junction and -1 if it starts there. The smoothing of the
  # sign matches that of ADIncompressibleEnergySPScalarKernel.
  [split]
    type = ParsedODEKernel
    expression = 'Tsplit - ((mH + mH^2 / sqrt(mH^2 + 1e-8)) * T11 +
                            (-m1 + m1^2 / sqrt(m1^2 + 1e-8)) * T21 +
                            (-m2 + m2^2 / sqrt(m2^2 + 1e-8)) * T31 +
                            (-m3 + m3^2 / sqrt(m3^2 + 1e-8)) * T41 +
                            (-m4 + m4^2 / sqrt(m4^2 + 1e-8)) * T51) /
                           ((mH + mH^2 / sqrt(mH^2 + 1e-8)) +
                            (-m1 + m1^2 / sqrt(m1^2 + 1e-8)) +
                            (-m2 + m2^2 / sqrt(m2^2 + 1e-8)) +
                            (-m3 + m3^2 / sqrt(m3^2 + 1e-8)) +
                            (-m4 + m4^2 / sqrt(m4^2 + 1e-8)))'
    variable = Tsplit
    coupled_variables = 'mH m1 m2 m3 m4 T11 T21 T31 T41 T51'
  []
  [mix]
    type = ParsedODEKernel
    expression = 'Tmerge - ((-mH + mH^2 / sqrt(mH^2 + 1e-8)) * T11 +
                            (m1 + m1^2 / sqrt(m1^2 + 1e-8)) * T21 +
                            (m2 + m2^2 / sqrt(m2^2 + 1e-8)) * T31 +
                            (m3 + m3^2 / sqrt(m3^2 + 1e-8)) * T41 +
                            (m4 + m4^2 / sqrt(m4^2 + 1e-8)) * T51) /
                           ((-mH + mH^2 / sqrt(mH^2 + 1e-8)) +
                            (m1 + m1^2 / sqrt(m1^2 + 1e-8)) +
                            (m2 + m2^2 / sqrt(m2^2 + 1e-8)) +
                            (m3 + m3^2 / sqrt(m3^2 + 1e-8)) +
                            (m4 + m4^2 / sqrt(m4^2 + 1e-8)))'
    variable = Tmerge
    coupled_variables = 'mH m1 m2 m3 m4 T11 T21 T31 T41 T51'
  []
[]

[Postprocessors]
  [flow_H]
    type = ScalarVariable
    variable = mH
    execute_on = 'TIMESTEP_END'
  []
  [flow_1]
    type = ScalarVariable
    variable = m1
    execute_on = 'TIMESTEP_END'
  []
  [flow_2]
    type = ScalarVariable
    variable = m2
    execute_on = 'TIMESTEP_END'
  []
  [flow_3]
    type = ScalarVariable
    variable = m3
    execute_on = 'TIMESTEP_END'
  []
  [flow_4]
    type = ScalarVariable
    variable = m4
    execute_on = 'TIMESTEP_END'
  []
  [dP_loop]
    type = ScalarVariable
    variable = dPc
    execute_on = 'TIMESTEP_END'
  []
  [T_split]
    type = ScalarVariable
    variable = Tsplit
    execute_on = 'TIMESTEP_END'
  []
  [T_merge]
    type = ScalarVariable
    variable = Tmerge
    execute_on = 'TIMESTEP_END'
  []
  [mass_imbalance]
    type = ParsedPostprocessor
    expression = 'flow_H - flow_1 - flow_2 - flow_3 - flow_4'
    pp_names = 'flow_H flow_1 flow_2 flow_3 flow_4'
    execute_on = 'TIMESTEP_END'
  []
[]

[Executioner]
  type = Transient
  end_time = 200
  [TimeStepper]
    type = IterationAdaptiveDT
    growth_factor = 1.4
    dt = 1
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
