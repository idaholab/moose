# Added to core_mixed.i: the 19-pin assemblies get a smaller pin diameter and Dpin gets the default
# initial condition, which must give each assembly's pins the diameter of that assembly.
[TriSubChannelMesh]
  [large]
    pin_diameter = 0.02
  []
[]

[ICs]
  inactive = Dpin_ic
[]

[Postprocessors]
  [Dpin_small_min]
    type = NodalExtremeValue
    variable = Dpin
    value_type = min
    block = fuel_pins_0
  []
  [Dpin_small_max]
    type = NodalExtremeValue
    variable = Dpin
    block = fuel_pins_0
  []
  [Dpin_large_min]
    type = NodalExtremeValue
    variable = Dpin
    value_type = min
    block = fuel_pins_1
  []
  [Dpin_large_max]
    type = NodalExtremeValue
    variable = Dpin
    block = fuel_pins_1
  []
[]

[Outputs]
  file_base = default_dpin_out
[]
