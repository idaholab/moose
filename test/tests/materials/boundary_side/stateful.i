!include interface.i

[Materials]
  [primary]
    type = StatefulMaterial
    boundary = interface
    boundary_side = primary
    initial_diffusivity = 5
  []
  [neighbor]
    type = StatefulMaterial
    boundary = interface
    boundary_side = neighbor
    initial_diffusivity = 2
    multiplier = 3
  []
  [resistance]
    type = ParsedMaterial
    boundary = interface
    boundary_side = both
    property_name = resistance
    material_property_names = diffusivity
    expression = '1 / diffusivity'
  []
  [unused]
    type = BoundaryMaterialReinitTest
    boundary = interface
    boundary_side = neighbor
    property = unused
    error_on_neighbor = true
  []
[]

[UserObjects]
  [jump]
    type = InterfaceQpMaterialPropertyRealUO
    boundary = interface
    property = resistance
    interface_value_type = jump_primary_minus_secondary
    execute_on = TIMESTEP_END
  []
  [increment]
    type = InterfaceQpMaterialPropertyRealUO
    boundary = interface
    property = diffusivity
    interface_value_type = secondary
    value_type = increment
    execute_on = TIMESTEP_END
  []
[]

[AuxVariables]
  [jump]
    family = MONOMIAL
    order = CONSTANT
  []
  [increment]
    family = MONOMIAL
    order = CONSTANT
  []
[]

[AuxKernels]
  [jump]
    type = InterfaceValueUserObjectAux
    boundary = interface
    variable = jump
    interface_uo_name = jump
    execute_on = TIMESTEP_END
  []
  [increment]
    type = InterfaceValueUserObjectAux
    boundary = interface
    variable = increment
    interface_uo_name = increment
    execute_on = TIMESTEP_END
  []
[]

[Postprocessors]
  [resistance_jump]
    type = ElementAverageValue
    block = 0
    variable = jump
    execute_on = TIMESTEP_END
  []
  [neighbor_increment]
    type = ElementAverageValue
    block = 0
    variable = increment
    execute_on = TIMESTEP_END
  []
[]

[Executioner]
  type = Transient
  dt = 1
  num_steps = 4
[]

[Outputs]
  csv = true
  execute_on = TIMESTEP_END
[]
