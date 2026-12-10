# Added to core_mixed.i: the positions of the pins of every assembly of the core
[Positions]
  [pin_positions]
    type = SCMPinPositions
    outputs = json
  []
[]

[Outputs]
  file_base = pin_positions_out
  csv = false
  json = true
[]
