# Evaluates ADMHDFormLossFunctorMaterial for a forward-flow segment, for the mirror-image
# reverse-flow segment (negated mass flow rate, inlet and outlet neighbor temperatures
# swapped), and for a segment at zero flow. The upwinded inlet temperature, and hence the
# coefficient, must be the same for the forward and reverse cases, and finite at zero flow.

Di = 0.05
flow_area = '${fparse pi / 4 * Di^2}'
wetted_perimeter = '${fparse pi * Di}'

[Mesh]
  type = GeneratedMesh
  dim = 1
  nx = 1
[]

[Variables]
  [m_fwd]
    family = SCALAR
    initial_condition = 1.0
  []
  [m_rev]
    family = SCALAR
    initial_condition = -1.0
  []
  [m_zero]
    family = SCALAR
    initial_condition = 0.0
  []
  [T_fluid]
    family = SCALAR
    initial_condition = 700
  []
  [T_a]
    family = SCALAR
    initial_condition = 650
  []
  [T_b]
    family = SCALAR
    initial_condition = 750
  []
[]

[FluidProperties]
  [lead]
    type = LeadFluidProperties
  []
[]

[FunctorMaterials]
  [K_fwd]
    type = ADMHDFormLossFunctorMaterial
    mass_flow_rate = m_fwd
    fluid_properties = lead
    T_fluid = T_fluid
    T_fluid_inlet = T_a
    T_fluid_outlet = T_b
    reference_pressure = 101300
    flow_area = ${flow_area}
    wetted_perimeter = ${wetted_perimeter}
    length = 1.0
    sigma_f = 4.8e6
    sigma_w = 1.0e6
    wall_thickness = 0.001
    field_strength = 1.0
  []
  [K_rev]
    type = ADMHDFormLossFunctorMaterial
    mass_flow_rate = m_rev
    fluid_properties = lead
    T_fluid = T_fluid
    T_fluid_inlet = T_b
    T_fluid_outlet = T_a
    reference_pressure = 101300
    flow_area = ${flow_area}
    wetted_perimeter = ${wetted_perimeter}
    length = 1.0
    sigma_f = 4.8e6
    sigma_w = 1.0e6
    wall_thickness = 0.001
    field_strength = 1.0
  []
  [K_zero]
    type = ADMHDFormLossFunctorMaterial
    mass_flow_rate = m_zero
    fluid_properties = lead
    T_fluid = T_fluid
    T_fluid_inlet = T_a
    T_fluid_outlet = T_b
    reference_pressure = 101300
    flow_area = ${flow_area}
    wetted_perimeter = ${wetted_perimeter}
    length = 1.0
    sigma_f = 4.8e6
    sigma_w = 1.0e6
    wall_thickness = 0.001
    field_strength = 1.0
  []
[]

[Postprocessors]
  [K_fwd]
    type = ADElementExtremeFunctorValue
    functor = K_fwd
    execute_on = 'INITIAL'
  []
  [K_rev]
    type = ADElementExtremeFunctorValue
    functor = K_rev
    execute_on = 'INITIAL'
  []
  [K_zero]
    type = ADElementExtremeFunctorValue
    functor = K_zero
    execute_on = 'INITIAL'
  []
[]

[Problem]
  solve = false
[]

[Executioner]
  type = Steady
[]

[Outputs]
  csv = true
  execute_on = 'INITIAL'
[]
