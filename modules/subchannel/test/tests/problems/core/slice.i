# Added to quad_assembly.i or quad_core.i: the outlet temperature of assembly 'assembly' as a matrix
[Outputs]
  [T_slice]
    type = QuadSubChannelNormalSliceValues
    variable = T
    height = 0.5
    assembly = ${assembly}
    file_base = slice_out.csv
  []
[]
