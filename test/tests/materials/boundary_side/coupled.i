!include interface.i

[AuxVariables]
  [w]
    family = MONOMIAL
    order = CONSTANT
    [InitialCondition]
      type = FunctionIC
      function = 'x'
    []
  []
  [difference]
    family = MONOMIAL
    order = CONSTANT
  []
[]

[Materials]
  [coefficient]
    type = ADParsedMaterial
    boundary = interface
    boundary_side = both
    property_name = coefficient
    coupled_variables = w
    expression = 'w'
  []
  [jump]
    type = PropertyJumpInterfaceMaterial
    property = coefficient
    boundary = interface
  []
[]

[AuxKernels]
  [difference]
    type = ADMaterialRealAux
    boundary = interface
    variable = difference
    property = jump
    execute_on = TIMESTEP_END
  []
[]

# The element averages of x are 0.5 and 1.5, so the jump is -1.
[Postprocessors]
  [jump]
    type = ElementAverageValue
    variable = difference
    block = 0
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
