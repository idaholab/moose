!include interface.i

[Materials]
  [primary]
    type = GenericConstantMaterial
    block = 0
    prop_names = 'diffusivity resistance'
    prop_values = '2 0.5'
  []
  [bulk]
    type = GenericConstantMaterial
    block = 1
    prop_names = diffusivity
    prop_values = 4
  []
  [surface]
    type = ParsedMaterial
    boundary = interface
    boundary_side = neighbor
    property_name = resistance
    material_property_names = diffusivity
    expression = '1 / diffusivity'
  []
[]

# At INITIAL, only surface requests diffusivity. Read it directly in a later execution stage.
[UserObjects]
  [resistance]
    type = InterfaceQpMaterialPropertyRealUO
    boundary = interface
    property = resistance
    interface_value_type = secondary
    execute_on = INITIAL
  []
  [diffusivity]
    type = InterfaceQpMaterialPropertyRealUO
    boundary = interface
    property = diffusivity
    interface_value_type = secondary
    execute_on = TIMESTEP_END
  []
[]

[AuxVariables]
  [resistance]
    family = MONOMIAL
    order = CONSTANT
  []
  [diffusivity]
    family = MONOMIAL
    order = CONSTANT
  []
[]

[AuxKernels]
  [resistance]
    type = InterfaceValueUserObjectAux
    boundary = interface
    variable = resistance
    interface_uo_name = resistance
    execute_on = INITIAL
  []
  [diffusivity]
    type = InterfaceValueUserObjectAux
    boundary = interface
    variable = diffusivity
    interface_uo_name = diffusivity
    execute_on = TIMESTEP_END
  []
[]

[Postprocessors]
  [neighbor_resistance]
    type = ElementAverageValue
    block = 0
    variable = resistance
    execute_on = TIMESTEP_END
  []
  [neighbor_diffusivity]
    type = ElementAverageValue
    block = 0
    variable = diffusivity
    execute_on = TIMESTEP_END
  []
[]

[Executioner]
  type = Steady
[]

[Outputs]
  csv = true
  execute_on = TIMESTEP_END
[]
