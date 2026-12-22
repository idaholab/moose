# Two blocks with temperature-dependent (block 0) and constant (block 1) properties; the time
# derivative kernel takes specific_heat_dT from HeatConductionMaterial by default
[Mesh]
  [gen]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 2
    ny = 1
  []
  [block1]
    type = SubdomainBoundingBoxGenerator
    input = gen
    bottom_left = '0.5 0 0'
    top_right = '1 1 0'
    block_id = 1
  []
[]

[Variables]
  [T]
  []
[]

[Kernels]
  [heat]
    type = HeatConduction
    variable = T
  []
  [time]
    type = HeatConductionTimeDerivative
    variable = T
  []
[]

[BCs]
  [left]
    type = DirichletBC
    variable = T
    boundary = left
    value = 1
  []
  [right]
    type = DirichletBC
    variable = T
    boundary = right
    value = 2
  []
[]

[Materials]
  [thermal0]
    type = HeatConductionMaterial
    block = 0
    temperature = T
    thermal_conductivity_temperature_function = '1 + t'
    specific_heat_temperature_function = '1 + t'
  []
  [thermal1]
    type = HeatConductionMaterial
    block = 1
    temperature = T
    thermal_conductivity = 1
    specific_heat = 1
  []
  [density]
    type = GenericConstantMaterial
    prop_names = density
    prop_values = 1
  []
[]

[Executioner]
  type = Transient
  num_steps = 1
  solve_type = NEWTON
[]
