# Added to assembly.i or core_mixed.i: the heat rates from the pins and the duct of assembly
# 'assembly'
[Postprocessors]
  [pin_power]
    type = SCMPinPowerPostprocessor
    assembly = ${assembly}
  []
  [duct_heat_rate]
    type = SCMDuctHeatRatePostprocessor
    assembly = ${assembly}
  []
[]
